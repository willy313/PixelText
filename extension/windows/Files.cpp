#include "Files.hpp"
#include <commdlg.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <fstream>
#include <iterator>
#ifdef _MSC_VER
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")
#endif

namespace pixeltext
{

using Microsoft::WRL::ComPtr;

namespace
{

// Windows' folder window and its picture reader need COM. Fusion has usually started it already.
class Com
{
public:
	Com() : started(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {}
	~Com()
	{
		if (started)
			CoUninitialize();
	}
	Com(const Com&) = delete;

private:
	const bool started;
};

OPENFILENAMEW fileDialog(HWND parent, const wchar_t* types, std::wstring& file)
{
	OPENFILENAMEW dialog{};
	dialog.lStructSize = sizeof(dialog);
	dialog.hwndOwner = parent;
	dialog.lpstrFilter = types;
	dialog.lpstrFile = file.data();
	dialog.nMaxFile = static_cast<DWORD>(file.size());
	dialog.Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_EXPLORER;
	return dialog;
}

}

// ---- Choosing ----

std::vector<Path> chooseFiles(HWND parent, const wchar_t* types, bool several)
{
	std::wstring chosen(32768, L'\0');
	OPENFILENAMEW dialog = fileDialog(parent, types, chosen);
	dialog.Flags |= OFN_FILEMUSTEXIST | (several ? OFN_ALLOWMULTISELECT : 0);
	if (!GetOpenFileNameW(&dialog))
		return {};

	// One file: its path. Several: the folder and then each name, with a zero between them.
	std::vector<Path> parts;
	for (const wchar_t* part = chosen.c_str(); *part; part += std::wcslen(part) + 1)
		parts.emplace_back(part);
	if (parts.size() < 2)
		return parts;
	std::vector<Path> files;
	for (std::size_t i = 1; i < parts.size(); ++i)
		files.push_back(parts[0] / parts[i]);
	return files;
}

Path chooseFileToSave(HWND parent, const wchar_t* types, const wchar_t* ending)
{
	std::wstring chosen(32768, L'\0');
	OPENFILENAMEW dialog = fileDialog(parent, types, chosen);
	dialog.lpstrDefExt = ending;
	dialog.Flags |= OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
	return GetSaveFileNameW(&dialog) ? Path(chosen.c_str()) : Path();
}

Path chooseFolder(HWND parent, const wchar_t* title)
{
	const Com com;
	ComPtr<IFileOpenDialog> dialog;
	ComPtr<IShellItem> chosen;
	PWSTR path = nullptr;
	if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
		return {};
	dialog->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR);
	dialog->SetTitle(title);
	if (FAILED(dialog->Show(parent)) || FAILED(dialog->GetResult(&chosen)) || FAILED(chosen->GetDisplayName(SIGDN_FILESYSPATH, &path)))
		return {};
	const Path result = path;
	CoTaskMemFree(path);
	return result;
}

// ---- Contents ----

std::string readFile(const Path& path)
{
	std::ifstream file(path, std::ios::binary);
	return { std::istreambuf_iterator<char>(file), {} };
}

bool writeFile(const Path& path, const std::string& contents)
{
	std::ofstream file(path, std::ios::binary);
	file << contents;
	file.close();
	return !file.fail();
}

std::string nameOf(const Path& path)
{
	std::error_code error;
	return utf8((std::filesystem::is_directory(path, error) ? path.filename() : path.stem()).wstring());
}

// ---- Pictures ----

namespace
{

// A number that a GIF file has beside its pixels; 0 when it is not there
int numberIn(IWICMetadataQueryReader* reader, const wchar_t* name)
{
	PROPVARIANT value;
	PropVariantInit(&value);
	if (!reader || FAILED(reader->GetMetadataByName(name, &value)))
		return 0;
	const int number = value.vt == VT_UI2 ? value.uiVal : value.vt == VT_UI1 ? value.bVal : 0;
	PropVariantClear(&value);
	return number;
}

bool readPixels(IWICBitmapSource* source, Image& image)
{
	ComPtr<IWICBitmapSource> converted;
	if (FAILED(WICConvertBitmapSource(GUID_WICPixelFormat32bppPBGRA, source, &converted)))
		return false;
	const WICRect part{ 0, 0, image.width, image.height };
	const UINT rowSize = static_cast<UINT>(image.width) * 4;
	return SUCCEEDED(converted->CopyPixels(&part, rowSize, rowSize * static_cast<UINT>(image.height), reinterpret_cast<BYTE*>(image.pixels.data())));
}

bool readGifFrame(IWICBitmapFrameDecode* source, GifFrame& frame)
{
	ComPtr<IWICMetadataQueryReader> numbers;
	source->GetMetadataQueryReader(&numbers);
	frame.left = numberIn(numbers.Get(), L"/imgdesc/Left");
	frame.top = numberIn(numbers.Get(), L"/imgdesc/Top");
	constexpr int fastest = 2, standard = 10;      // as in web browsers, which show faster ones with the standard speed
	const int duration = numberIn(numbers.Get(), L"/grctlext/Delay");
	frame.duration = duration < fastest ? standard : duration;
	const int disposal = numberIn(numbers.Get(), L"/grctlext/Disposal");
	frame.afterIt = disposal == 2 ? GifFrame::Clear : disposal == 3 ? GifFrame::GoBack : GifFrame::Stay;
	return readPixels(source, frame.image);
}

}

std::shared_ptr<const Picture> readPicture(const Path& path, std::string& error)
{
	const Com com;
	ComPtr<IWICImagingFactory> factory;
	ComPtr<IWICBitmapDecoder> decoder;
	UINT count = 0;
	GUID format{};
	error = "This is not a .png or .gif picture, or it is damaged.";
	if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))
		|| FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder))
		|| FAILED(decoder->GetFrameCount(&count)) || FAILED(decoder->GetContainerFormat(&format)))
		return nullptr;

	int width = 0, height = 0;
	std::vector<GifFrame> frames;
	for (UINT i = 0; i < count; ++i)
	{
		ComPtr<IWICBitmapFrameDecode> source;
		UINT frameWidth = 0, frameHeight = 0;
		if (FAILED(decoder->GetFrame(i, &source)) || FAILED(source->GetSize(&frameWidth, &frameHeight)))
			return nullptr;
		if (i == 0)
		{
			ComPtr<IWICMetadataQueryReader> numbers;
			decoder->GetMetadataQueryReader(&numbers);
			width = std::max(static_cast<int>(frameWidth), numberIn(numbers.Get(), L"/logscrdesc/Width"));
			height = std::max(static_cast<int>(frameHeight), numberIn(numbers.Get(), L"/logscrdesc/Height"));
			if (const std::string problem = findProblem(width, height, count); !problem.empty())
			{
				error = problem;
				return nullptr;
			}
		}
		GifFrame& frame = frames.emplace_back();
		frame.image = Image(static_cast<int>(std::min(frameWidth, static_cast<UINT>(width))), static_cast<int>(std::min(frameHeight, static_cast<UINT>(height))));
		if (!(format == GUID_ContainerFormatGif ? readGifFrame(source.Get(), frame) : readPixels(source.Get(), frame.image)))
			return nullptr;
	}
	error.clear();
	return std::make_shared<Picture>(Picture{ nameOf(path), completeFrames(width, height, frames) });
}

void addPictures(HWND parent, const std::vector<Path>& files, PictureList& pictures)
{
	constexpr int mostShown = 8;
	std::string problems;
	int count = 0;
	for (const Path& file : files)
	{
		std::string error;
		if (const auto picture = readPicture(file, error))
			pictures.add(picture);
		else if (++count <= mostShown)
			problems += "\n\n" + utf8(file.filename().wstring()) + "\n" + error;
	}
	if (count > mostShown)
		problems += "\n\nand " + std::to_string(count - mostShown) + " more";
	if (count > 0)
		MessageBoxW(parent, wide("These pictures cannot be used:" + problems).c_str(), L"Pixel Text", MB_OK | MB_ICONWARNING);
}

// ---- Folders ----

namespace
{

template <class Wanted>
std::vector<Path> entriesOf(const Path& folder, Wanted&& wanted)
{
	std::vector<Path> found;
	std::error_code error;                          // a folder that may not be opened counts as empty
	for (std::filesystem::directory_iterator entry(folder, error), end; !error && entry != end; entry.increment(error))
		if (wanted(*entry))
			found.push_back(entry->path());
	std::sort(found.begin(), found.end(), [](const Path& a, const Path& b) { return lowerCase(nameOf(a)) < lowerCase(nameOf(b)); });
	return found;
}

}

std::vector<Path> picturesIn(const Path& folder)
{
	return entriesOf(folder, [](const std::filesystem::directory_entry& entry)
	{
		const std::string ending = lowerCase(utf8(entry.path().extension().wstring()));
		std::error_code error;
		return (ending == ".png" || ending == ".gif") && entry.is_regular_file(error);
	});
}

std::vector<Path> foldersIn(const Path& folder)
{
	return entriesOf(folder, [](const std::filesystem::directory_entry& entry)
	{
		std::error_code error;
		return entry.is_directory(error);
	});
}

}
