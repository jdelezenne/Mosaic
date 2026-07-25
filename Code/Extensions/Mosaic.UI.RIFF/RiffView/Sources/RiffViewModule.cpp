#include "RiffViewModule.hpp"

#include "Mosaic/Providers/ProviderService.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/UI/DocumentView.hpp"
#include "Mosaic/UI/ImGui.hpp"
#include "Mosaic/UI/ViewProvider.hpp"

#include "Mosaic/Builtins/Data/Audio.hpp"
#include "Mosaic/Builtins/Data/Video.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Riff.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <optional>

namespace Mosaic::RiffUI
{
    namespace
    {
        struct Node
        {
            Riff::Chunk chunk;
            Vector<Node> children;
        };

        static void buildTree(Stream& s, Riff::Chunk const& parent, Node& out)
        {
            out.chunk = parent;
            if (parent.hasType)
            {
                Riff::enumerateChildren(s, parent, [&](Riff::Chunk const& c)
                                        {
                                            Node child;
                                            buildTree(s, c, child);
                                            out.children.append(std::move(child));
                                            return true;
                                        });
            }
        }

        static void renderNode(Node const& n)
        {
            String label = Riff::fourCCToString(n.chunk.id);
            if (n.chunk.hasType)
            {
                label += " (" + Riff::fourCCToString(n.chunk.type) + ")";
            }
            label += "  size=" + StringUtilities::toString(n.chunk.size);
            if (!n.children.isEmpty())
            {
                if (ImGui::treeNode(label))
                {
                    for (auto const& c : n.children)
                    {
                        renderNode(c);
                    }
                    ImGui::treePop();
                }
            }
            else
            {
                ImGui::bulletText(label);
            }
        }

        class RiffView final : public UI::DocumentView
        {
        private:
            Optional<Node> root;
            String path;

        public:
            RiffView() = default;

            bool load() override
            {
                path = getPath();
                if (path.isEmpty())
                {
                    return false;
                }

                FileStream fs;
                if (!fs.open(path, FileMode::Read))
                {
                    return false;
                }
                Riff::RiffRoot rr;
                if (!Riff::readRiffRoot(fs, rr))
                {
                    return false;
                }
                Node r;
                buildTree(fs, rr.chunk, r);
                root = std::move(r);
                return true;
            }

            void render() override
            {
                ImGui::textFormat("RIFF: {}", path);
                ImGui::separator();
                if (root.hasValue())
                {
                    renderNode(*root);
                }
                else
                {
                    ImGui::textColored(ImVec4(1, 0, 0, 1), "Failed to parse RIFF");
                }
            }
        };
    }

    bool RiffViewModule::initialize()
    {
        MOSAIC_REQUIRE_SERVICE(providerService, ProviderService);

        UI::DocumentViewInfo viewInfo{
            .id = "document.riff",
            .title = "RIFF",
            .icon = "📦",
            .description = "Visualize RIFF structure",
            .supportedTypes = {},
            .createView = []()
            {
                return std::unique_ptr<UI::View>(std::make_unique<RiffView>());
            },
        };

        providerService.registerProvider<UI::ViewProvider>(this, viewInfo);
        return true;
    }

    void RiffViewModule::finalize()
    {
    }
}

MOSAIC_MODULE(Mosaic::RiffUI::RiffViewModule, RiffView)
