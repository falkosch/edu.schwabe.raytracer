#include "raytracing/common/save_png.h"

#include <logging.h>
#include <memory>
#include <string>

#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>

static const auto Log = logging::scope("PNG");

namespace raytracer
{
  namespace
  {
    // Encodes with an initialized COM; the COM objects are released before the caller uninitializes it
    [[nodiscard]] bool encodePNG(const std::string& filename, const int width, const int height, const int stride,
                                 const unsigned char* bgrData)
    {
      using Microsoft::WRL::ComPtr;

      const auto w = static_cast<UINT>(width);
      const auto h = static_cast<UINT>(height);

      ComPtr<IWICImagingFactory> factory;
      if (FAILED(CoCreateInstance(
        CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
      {
        Log.error([] { return "WIC factory creation failed"; });
        return false;
      }

      const int wideLen = MultiByteToWideChar(CP_UTF8, 0, filename.c_str(), -1, nullptr, 0);
      const auto wideFilename = std::make_unique<wchar_t[]>(wideLen);
      MultiByteToWideChar(CP_UTF8, 0, filename.c_str(), -1, wideFilename.get(), wideLen);

      ComPtr<IWICStream> stream;
      if (FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromFilename(wideFilename.get(), GENERIC_WRITE)))
      {
        Log.error([fn = filename] { return "opening file " + fn + " for writing failed"; });
        return false;
      }

      ComPtr<IWICBitmapEncoder> encoder;
      if (FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
        FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)))
      {
        Log.error([] { return "PNG encoder initialization failed"; });
        return false;
      }

      ComPtr<IWICBitmapFrameEncode> frame;
      if (FAILED(encoder->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)))
      {
        Log.error([] { return "PNG frame creation failed"; });
        return false;
      }

      auto pixelFormat = GUID_WICPixelFormat24bppBGR;
      if (FAILED(frame->SetSize(w, h)) || FAILED(frame->SetPixelFormat(&pixelFormat)))
      {
        Log.error([] { return "PNG frame setup failed"; });
        return false;
      }

      // BMP data is stored bottom-up, but PNG expects top-down — write rows in reverse
      const auto strideBytes = static_cast<UINT>(stride);
      for (UINT row = 0; row < h; ++row)
      {
        if (const auto srcRow = (h - 1 - row) * strideBytes;
            FAILED(frame->WritePixels(1, strideBytes, strideBytes, const_cast<BYTE *>(bgrData + srcRow))))
        {
          Log.error([r = row] { return "PNG pixel write failed at row " + std::to_string(r); });
          return false;
        }
      }

      const bool ok = SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
      if (!ok)
      {
        Log.error([] { return "PNG commit failed"; });
      }
      return ok;
    }
  }

  bool savePNG(const std::string& filename, const int width, const int height, const int stride,
               const unsigned char* bgrData)
  {
    const auto comInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool comOwned = SUCCEEDED(comInit);
    if (!comOwned && comInit != RPC_E_CHANGED_MODE)
    {
      Log.error([] { return "COM initialization failed"; });
      return false;
    }

    const auto encoded = encodePNG(filename, width, height, stride, bgrData);

    if (comOwned) CoUninitialize();
    return encoded;
  }
}
