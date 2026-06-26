#include "Mosaic/UI/Platform/Platform.hpp"

#if defined(MOSAIC_PLATFORM_WINDOWS)
#include <objbase.h>
#endif

namespace Mosaic::UI::Platform
{
    bool initialize()
    {
#if defined(MOSAIC_PLATFORM_WINDOWS)
        MOSAIC_LOG_DEBUG("Application", "Initializing COM library on Windows");
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(hr))
        {
            MOSAIC_LOG_ERROR("Application", "Failed to initialize COM library: 0x{:08X}", static_cast<uint32>(hr));
            return false;
        }

        MOSAIC_LOG_DEBUG("Application", "COM library initialized successfully");
#endif
        return true;
    }

    bool finalize()
    {
#if defined(MOSAIC_PLATFORM_WINDOWS)
        MOSAIC_LOG_DEBUG("Application", "Finalizing COM library on Windows");
        CoUninitialize();
        MOSAIC_LOG_DEBUG("Application", "COM library finalized successfully");
#endif
        return true;
    }

#if defined(MOSAIC_PLATFORM_WINDOWS)

    GLuint SystemIconService::createTextureFromHICON(HICON hIcon, int& width, int& height)
    {
        Vector<uint8> const pixels = extractPixelsFromHICON(hIcon, width, height);
        if (pixels.isEmpty())
        {
            return 0;
        }

        return createGLTexture(pixels, width, height);
    }

    Vector<uint8> extractPixelsFromHICON(HICON hIcon, int& width, int& height)
    {
        ICONINFO iconInfo;
        if (!GetIconInfo(hIcon, &iconInfo))
        {
            return {};
        }

        BITMAP bitmap;
        if (!GetObject(iconInfo.hbmColor, sizeof(bitmap), &bitmap))
        {
            DeleteObject(iconInfo.hbmColor);
            DeleteObject(iconInfo.hbmMask);
            return {};
        }

        width = bitmap.bmWidth;
        height = bitmap.bmHeight;

        HDC const hdc = GetDC(nullptr);
        HDC const hdcMem = CreateCompatibleDC(hdc);

        // Create bitmap info header
        BITMAPINFOHEADER bi = {};
        bi.biSize = sizeof(BITMAPINFOHEADER);
        bi.biWidth = width;
        bi.biHeight = -height;  // Top-down DIB
        bi.biPlanes = 1;
        bi.biBitCount = 32;
        bi.biCompression = BI_RGB;

        Vector<uint8> pixels(width * height * 4);

        // Get bitmap bits
        if (GetDIBits(hdcMem, iconInfo.hbmColor, 0, height, pixels, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS) == 0)
        {
            pixels.removeAll();
        }
        else
        {
            // Convert BGRA to RGBA and premultiply alpha
            for (int i = 0; i < width * height; ++i)
            {
                uint8* const pixel = &pixels[i * 4];
                uint8 const b = pixel[0];
                uint8 const g = pixel[1];
                uint8 const r = pixel[2];
                uint8 const a = pixel[3];

                // Swap B and R channels (BGRA -> RGBA)
                pixel[0] = r;
                pixel[1] = g;
                pixel[2] = b;
                pixel[3] = a;

                // If alpha is 0, the icon might not have alpha channel data
                // In that case, make the pixel fully opaque if it's not black
                if (a == 0 && (r != 0 || g != 0 || b != 0))
                {
                    pixel[3] = 255;
                }
            }
        }

        DeleteDC(hdcMem);
        ReleaseDC(nullptr, hdc);
        DeleteObject(iconInfo.hbmColor);
        DeleteObject(iconInfo.hbmMask);

        return pixels;
    }

    bool convertHICONToGLFWImage(HICON hIcon, GLFWimage* outImage)
    {
        ICONINFO iconInfo;
        if (!GetIconInfo(hIcon, &iconInfo))
        {
            return false;
        }

        BITMAP bitmap;
        GetObject(iconInfo.hbmColor, sizeof(BITMAP), &bitmap);
        int width = bitmap.bmWidth;
        int height = bitmap.bmHeight;

        BITMAPINFOHEADER bi = {};
        bi.biSize = sizeof(BITMAPINFOHEADER);
        bi.biWidth = width;
        bi.biHeight = -height;  // negative to avoid flipping
        bi.biPlanes = 1;
        bi.biBitCount = 32;
        bi.biCompression = BI_RGB;

        HDC hdc = GetDC(NULL);
        uint8* pixels = new uint8[width * height * 4];
        GetDIBits(hdc, iconInfo.hbmColor, 0, height, pixels, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS);
        ReleaseDC(NULL, hdc);

        for (int i = 0; i < width * height; ++i)
        {
            uint8* p = &pixels[i * 4];
            std::swap(p[0], p[2]);  // B <-> R
        }

        outImage->width = width;
        outImage->height = height;
        outImage->pixels = pixels;

        DeleteObject(iconInfo.hbmColor);
        DeleteObject(iconInfo.hbmMask);
        return true;
    }

    void setGLFWIconFromResource(GLFWwindow* window, int iconNameID)
    {
        HICON hIcon = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(iconNameID));
        if (hIcon == NULL)
        {
            return;
        }

        GLFWimage image;
        if (convertHICONToGLFWImage(hIcon, &image))
        {
            glfwSetWindowIcon(window, 1, &image);
            delete[] image.pixels;
        }
    }

#endif
}
