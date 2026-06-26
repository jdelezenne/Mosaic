#include "ImageCommands.hpp"

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"

namespace Mosaic
{
    using Console::CommandContext;
    using Console::CommandResult;

    static void renderFrameInfo(Data::ImageFrame const& f, int index)
    {
        StringBuilder sb;
        if (index >= 0)
        {
            sb.appendFormat("Frame {}:\n", index);
        }
        sb.appendFormat("  Size: {}x{}\n", f.image.width, f.image.height);
        sb.appendFormat("  Channels: {}\n", f.image.channels);
        sb.appendFormat("  Bit depth: {}\n", f.image.bitDepth);
        sb.appendFormat("  Format: {}\n", static_cast<int>(f.image.format));
        if (f.durationMs.hasValue())
        {
            sb.appendFormat("  Duration: {} ms\n", *f.durationMs);
        }
        Console::write(sb.takeString());
    }

    void registerImageCommands(Console::ConsoleCommandBuilder& data)
    {
        auto image = data.subcommand("image", "Image tools");

        image
            .subcommand("view", "Show image info")
            .arg("id", "Image resource id", true)
            .flag('f', "frame", "Frame index", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data image view <id> [--frame N]");
                    }
                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }
                    auto decoderOpt = dataService.getResourceDecoder(*idOpt);

                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Resource not found");
                    }
                    auto const* img = static_cast<Data::Image const*>(decoderOpt.getValue()->getData());

                    if (img == nullptr || !img->isValid())
                    {
                        return CommandResult::makeError("Not an image");
                    }

                    if (context.has("frame"))
                    {
                        int frameIndex = context.get<int>("frame", -1);
                        if (frameIndex < 0 || frameIndex >= static_cast<int>(img->frames.getCount()))
                        {
                            return CommandResult::makeError("Invalid frame index");
                        }
                        renderFrameInfo(img->frames[static_cast<usize>(frameIndex)], frameIndex);
                        return CommandResult::makeSuccess();
                    }

                    usize const count = img->frames.getCount();

                    if (count <= 1)
                    {
                        renderFrameInfo(img->frames.front(), -1);
                        return CommandResult::makeSuccess();
                    }

                    Console::writeLine(String("Frames: ") + StringUtilities::toString(static_cast<uint64>(count)) + (img->isAnimated() ? String(" (animated)") : String("")));
                    for (usize i = 0; i < count; ++i)
                    {
                        renderFrameInfo(img->frames[i], static_cast<int>(i));
                    }
                    return CommandResult::makeSuccess();
                });
    }
}
