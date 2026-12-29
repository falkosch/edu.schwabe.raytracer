#include "raytracing/common/load_coded_image.h"

#include <logging.h>
#include <cstdint>
#include <memory>
#include <string>

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

static const auto Log = logging::scope("Image");

namespace raytracer
{
  namespace
  {
    using Microsoft::WRL::ComPtr;

    // The decoder of a file, by its name
    [[nodiscard]] ComPtr<IWICBitmapDecoder> decoderOf(IWICImagingFactory& factory, const std::string& filename)
    {
      const int wideLen = MultiByteToWideChar(CP_UTF8, 0, filename.c_str(), -1, nullptr, 0);
      const auto wideFilename = std::make_unique<wchar_t[]>(wideLen);
      MultiByteToWideChar(CP_UTF8, 0, filename.c_str(), -1, wideFilename.get(), wideLen);

      ComPtr<IWICBitmapDecoder> decoder;
      if (
        FAILED(factory.CreateDecoderFromFilename(
          wideFilename.get(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder
        ))
      )
      {
        Log.error([fn = filename] { return "opening file " + fn + " for reading failed"; });
        return nullptr;
      }
      return decoder;
    }

    // The decoder of a file's bytes, which must outlive it
    [[nodiscard]] ComPtr<IWICBitmapDecoder>
    decoderOf(IWICImagingFactory& factory, const std::span<const unsigned char> file, const std::string& name)
    {
      ComPtr<IWICStream> stream;
      ComPtr<IWICBitmapDecoder> decoder;
      if (
        file.empty() || file.size() > MAXDWORD || FAILED(factory.CreateStream(&stream))
        || FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(file.data()), static_cast<DWORD>(file.size())))
        || FAILED(factory.CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder))
      )
      {
        Log.error([name] { return "Image " + name + " is no image that decodes"; });
        return nullptr;
      }
      return decoder;
    }

    // Decodes an image of the format, "" for either, that the function gives a decoder of, with an initialized COM; the
    // COM objects are released before the caller uninitializes it
    template <typename DecoderOf>
    [[nodiscard]] bool decodeImage(
      const DecoderOf& makeDecoder, const std::string& filename, const std::string_view format, int& width, int& height,
      std::vector<unsigned char>& bgrData, const bool withAlpha
    )
    {
      ComPtr<IWICImagingFactory> factory;
      if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
      {
        Log.error([] { return "WIC factory creation failed"; });
        return false;
      }
      const ComPtr<IWICBitmapDecoder> decoder = makeDecoder(*factory.Get());
      if (!decoder)
      {
        return false;
      }

      // by its content, not by its name
      GUID containerFormat;
      if (
        FAILED(decoder->GetContainerFormat(&containerFormat))
        || !(
          (containerFormat == GUID_ContainerFormatJpeg && format != "PNG")
          || (containerFormat == GUID_ContainerFormatPng && format != "JPEG")
        )
      )
      {
        Log.error([fn = filename, f = format.empty() ? "PNG or JPEG" : std::string(format)]
                  { return "File " + fn + " is not a " + f + " file"; });
        return false;
      }

      ComPtr<IWICBitmapFrameDecode> frame;
      ComPtr<IWICFormatConverter> converter;
      if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(
          frame.Get(), withAlpha ? GUID_WICPixelFormat32bppBGRA : GUID_WICPixelFormat24bppBGR,
          WICBitmapDitherTypeNone, nullptr, 0.0,
          WICBitmapPaletteTypeCustom)))
      {
        Log.error([fn = filename] { return "decoding of " + fn + " failed"; });
        return false;
      }

      UINT w = 0;
      UINT h = 0;
      if (FAILED(converter->GetSize(&w, &h)))
      {
        Log.error([fn = filename] { return "size of " + fn + " unknown"; });
        return false;
      }

      // larger images aren't decoded, whatever their header says (as Radiance HDR files): 2^28 pixels
      constexpr std::uint64_t MaxPixels = std::uint64_t{1} << 28;
      if (w == 0 || h == 0 || std::uint64_t{w} * h > MaxPixels)
      {
        Log.error([fn = filename, w, h]
                  { return fn + " has " + std::to_string(w) + "x" + std::to_string(h) + " pixels, too many or none"; });
        return false;
      }

      // the files store the top row first, the bitmap the bottom row first: read the rows in reverse
      const auto stride = withAlpha ? 4u * w : (3u * w + 3u) & ~3u;
      bgrData.assign(static_cast<std::size_t>(stride) * h, 0);
      for (UINT row = 0; row < h; ++row)
      {
        const WICRect rect{0, static_cast<INT>(row), static_cast<INT>(w), 1};
        if (FAILED(converter->CopyPixels(&rect, stride, stride, bgrData.data() + std::size_t{h - 1 - row} * stride)))
        {
          Log.error([r = row] { return "pixel read failed at row " + std::to_string(r); });
          return false;
        }
      }

      width = static_cast<int>(w);
      height = static_cast<int>(h);
      return true;
    }

    // Decodes with COM initialized for the call
    template <typename DecoderOf>
    [[nodiscard]] bool decodeWithCom(
      const DecoderOf& makeDecoder, const std::string& filename, const std::string_view format, int& width, int& height,
      std::vector<unsigned char>& bgrData, const bool withAlpha
    )
    {
      const auto comInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
      const bool comOwned = SUCCEEDED(comInit);
      if (!comOwned && comInit != RPC_E_CHANGED_MODE)
      {
        Log.error([] { return "COM initialization failed"; });
        return false;
      }

      const auto decoded = decodeImage(makeDecoder, filename, format, width, height, bgrData, withAlpha);

      if (comOwned)
        CoUninitialize();
      return decoded;
    }
  }

  bool loadCodedImage(
    const std::string& filename, const std::string_view format, int& width, int& height,
    std::vector<unsigned char>& bgrData, const bool withAlpha
  )
  {
    return decodeWithCom(
      [&filename](IWICImagingFactory& factory) { return decoderOf(factory, filename); }, filename, format, width,
      height, bgrData, withAlpha
    );
  }

  bool decodeCodedImage(
    const std::span<const unsigned char> file, const std::string& name, int& width, int& height,
    std::vector<unsigned char>& bgrData, const bool withAlpha
  )
  {
    return decodeWithCom(
      [file, &name](IWICImagingFactory& factory) { return decoderOf(factory, file, name); }, name, {}, width, height,
      bgrData, withAlpha
    );
  }
}
