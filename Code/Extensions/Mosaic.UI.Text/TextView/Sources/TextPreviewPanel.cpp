#include "TextPreviewPanel.hpp"

#include "Mosaic/Builtins/Data/Text.hpp"
#include "Mosaic/Builtins/Decoders/TextDecoder.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/UI/ImGui.hpp"

namespace Mosaic::UI
{
    bool TextPreviewPanel::load(Data::DataHandle const& handle)
    {
        if (handle.getType().typeId == MOSAIC_TYPE_ID(Data::Text))
        {
            auto decoder = handle.getDecoder();
            TextDecoder* textDecoder = dynamic_cast<TextDecoder*>(decoder.get());
            if (textDecoder != nullptr)
            {
                StringView contentView = textDecoder->getContent();
                content = String(contentView);
                return true;
            }
            return false;
        }

        if (handle.getType().typeId == Mosaic::getTypeId<String>())
        {
            auto decoder = handle.getDecoder();
            void const* payload = decoder ? decoder->getData() : nullptr;
            if (payload != nullptr)
            {
                content = *static_cast<String const*>(payload);
                return true;
            }
        }

        return false;
    }

    void TextPreviewPanel::render(ImVec2 avail, UI::PreviewRenderMode renderMode, [[maybe_unused]] UI::PreviewBackgroundMode backgroundMode)
    {
        if (renderMode == UI::PreviewRenderMode::Thumbnail || renderMode == UI::PreviewRenderMode::ThumbnailLive)
        {
            float side = std::min(avail.x, avail.y);
            ImDrawList* draw = ImGui::GetWindowDrawList();
            ImVec2 pos = ImGui::GetCursorScreenPos();
            ImVec2 max = ImVec2(pos.x + side, pos.y + side);
            draw->AddRectFilled(pos, max, ImGui::getColorU32(ImGui::Color::FrameBg), 4.0f);
            draw->AddRect(pos, max, ImGui::getColorU32(ImGui::Color::Border), 4.0f);
            draw->PushClipRect(pos, max, true);

            float const padding = 6.0f;
            float x = pos.x + padding;
            float y = pos.y + padding;
            float const maxW = std::max(0.0f, side - 2.0f * padding);

            ImFont* font = ImGui::GetFont();
            float const small = std::max(8.0f, ImGui::GetFontSize() * 0.5f);
            float const lineH = small + 2.0f;
            int const maxLines = static_cast<int>(std::floor((side - 2.0f * padding) / lineH));

            size_t start = 0;
            while (start < content.getCount() && std::isspace(static_cast<unsigned char>(content[start])))
            {
                ++start;
            }
            int lines = 0;
            ImU32 col = ImGui::getColorU32(ImGui::Color::Text);
            while (start < content.getCount() && lines < maxLines)
            {
                size_t nl = content.findFirstOf('\n', start);
                String line = content.substring(start, (nl == String::InvalidIndex) ? String::InvalidIndex : (nl - start));
                size_t nextStart = (nl == String::InvalidIndex) ? content.getCount() : nl + 1;

                bool nonEmpty = false;
                for (char c : line)
                {
                    if (!std::isspace(static_cast<unsigned char>(c)))
                    {
                        nonEmpty = true;
                        break;
                    }
                }
                if (!nonEmpty)
                {
                    start = nextStart;
                    continue;
                }

                ImVec2 sz = font ? font->CalcTextSizeA(small, FLT_MAX, 0.0f, line.asPointer()) : ImGui::measureText(line);
                if (sz.x > maxW)
                {
                    String ell = "...";
                    ImVec2 ellSz = font ? font->CalcTextSizeA(small, FLT_MAX, 0.0f, ell.asPointer()) : ImGui::measureText(ell);
                    float availW = std::max(0.0f, maxW - ellSz.x);
                    int left = 0;
                    int right = static_cast<int>(line.getCount());
                    int best = 0;
                    while (left <= right)
                    {
                        int mid = (left + right) / 2;
                        String t = line.substring(0, static_cast<size_t>(mid));
                        ImVec2 ts = font ? font->CalcTextSizeA(small, FLT_MAX, 0.0f, t.asPointer()) : ImGui::measureText(t);
                        if (ts.x <= availW)
                        {
                            best = mid;
                            left = mid + 1;
                        }
                        else
                        {
                            right = mid - 1;
                        }
                    }
                    line = line.substring(0, static_cast<size_t>(best)) + ell;
                }
                if (font)
                {
                    draw->AddText(font, small, ImVec2(x, y), col, line.asPointer());
                }
                else
                {
                    draw->AddText(ImVec2(x, y), col, line.asPointer());
                }
                y += lineH;
                lines++;
                if (nl == String::InvalidIndex)
                {
                    break;
                }
                start = nextStart;
            }

            draw->PopClipRect();
            ImGui::dummy(ImVec2(side, side));
            return;
        }

        float const maxH = std::max(0.0f, avail.y);
        float const previewMaxH = std::max(120.0f, std::min(480.0f, maxH));
        ImVec2 const size(avail.x, previewMaxH);
        ImGui::InputTextFlags flags = ImGui::InputTextFlags::ReadOnly | ImGui::InputTextFlags::NoHorizontalScroll;
        ImGui::inputTextMultiline("##TextPreviewReadonly", content, size, flags);
    }
}
