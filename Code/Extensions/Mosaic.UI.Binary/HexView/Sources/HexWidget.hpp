#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/Types.hpp"
#include "Mosaic/Core/Foundation.hpp"

struct ImFont;

namespace Mosaic::UI
{
    class HexWidget
    {
    public:
        // UI state
        int bytesPerRow = 16;
        bool showAscii = true;
        bool showOffsets = true;
        bool stretchToFit = false;

    private:
        Vector<uint8> const* data = nullptr;
        ::ImFont* monoFontPtr = nullptr;

        enum class Endianness
        {
            Little,
            Big
        };
        Endianness endianness = Endianness::Little;

        enum class SelectionSource
        {
            Hex,
            Ascii
        };
        SelectionSource selectionSource = SelectionSource::Hex;
        SelectionSource hoveredSource = SelectionSource::Hex;

        // Selection state shared between hex and ascii columns
        int selectedByteIndex = -1;
        int selectionStart = -1;
        int selectionEnd = -1;
        int hoveredByteIndex = -1;
        bool selectingWithMouse = false;

    public:
        HexWidget() = default;

        void setData(Vector<uint8> const* buffer)
        {
            data = buffer;
            selectedByteIndex = -1;
            selectionStart = -1;
            selectionEnd = -1;
        }

        Vector<uint8> const* getData() const
        {
            return data;
        }

        void setMonoFont(::ImFont* fontPtr)
        {
            monoFontPtr = fontPtr;
        }

        void setLittleEndian(bool little)
        {
            endianness = little ? Endianness::Little : Endianness::Big;
        }

        void setSelectedOffset(int index)
        {
            selectedByteIndex = index;
        }

        int getSelectedOffset() const
        {
            return selectedByteIndex;
        }

        void selectAll()
        {
            if (data != nullptr && data->getCount() > 0)
            {
                selectionStart = 0;
                selectionEnd = static_cast<int>(data->getCount()) - 1;
                selectedByteIndex = 0;
            }
        }

        void copySelectionAsHex();

        int getSelectedByteIndex() const { return selectedByteIndex; }
        bool getLittleEndian() const { return endianness == Endianness::Little; }

        void render(char const* idPrefix = "HexWidget");

        static char toPrintable(unsigned char c);
        static uint16_t readU16(Vector<uint8> const& buffer, size_t index, bool little);
        static uint32 readU24(Vector<uint8> const& buffer, size_t index, bool little);
        static uint32 readU32(Vector<uint8> const& buffer, size_t index, bool little);
        static uint64 readU64(Vector<uint8> const& buffer, size_t index, bool little);
        static int16_t toI16(uint16_t v);
        static int32 toI24(uint32 v);
        static int32 toI32(uint32 v);
        static int64 toI64(uint64 v);
        static float decodeFloat16(uint16_t bits);
        static float decodeBFloat16(uint16_t bits);
        static bool decodeULEB128(Vector<uint8> const& buffer, size_t index, uint64& outValue, size_t& outBytesConsumed);
        static bool decodeSLEB128(Vector<uint8> const& buffer, size_t index, int64& outValue, size_t& outBytesConsumed);
        static String toBinaryString(uint64 value, int bits);
        static String asciiString(Vector<uint8> const& buffer, size_t index, size_t maxLen);
        static String utf8First(Vector<uint8> const& buffer, size_t index);
        static String utf16First(Vector<uint8> const& buffer, size_t index, bool little);

    private:

        void renderContent(char const* idPrefix);
    };
}
