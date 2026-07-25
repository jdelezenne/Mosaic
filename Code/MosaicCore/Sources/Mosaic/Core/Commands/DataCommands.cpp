#include "Mosaic/Core/Commands/Commands.hpp"

#include "Mosaic/Core/Commands/ArchiveCommands.hpp"
#include "Mosaic/Core/Commands/HistoryCommands.hpp"
#include "Mosaic/Core/Commands/ImageCommands.hpp"
#include "Mosaic/Core/Commands/TextCommands.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/PropertyPath.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Data/ArchiveDecoder.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Data/Encoder.hpp"
#include "Mosaic/Data/Serializer.hpp"
#include "Mosaic/Network/Url.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/ConsoleSpinner.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileStream.hpp"
#include "Mosaic/Storage/Path.hpp"

#include <chrono>
#include <future>

#include <nlohmann/json.hpp>

namespace Mosaic
{
    namespace
    {
        Result<String, String> extractExtensionFromLocation(
            Data::DataService& dataService,
            String const& location,
            String const& containerIdStr)
        {
            String extension;

            if (!containerIdStr.isEmpty())
            {
                auto containerId = StringUtilities::tryParseUInt64(containerIdStr);
                if (!containerId.hasValue())
                {
                    return makeError(String("Invalid container id"));
                }

                auto containerDecoder = dataService.getResourceDecoder(containerId.getValue());
                if (!containerDecoder.hasValue())
                {
                    return makeError(String("Container not found"));
                }

                auto archive = dynamic_cast<ArchiveDecoder*>(containerDecoder.getValue());
                if (archive == nullptr)
                {
                    return makeError(String("Container is not an archive"));
                }

                extension = Path(location).extension();
            }
            else if (Network::UrlUtilities::isValid(location))
            {
                auto parsed = Network::UrlUtilities::parse(location);
                if (parsed.hasValue())
                {
                    extension = Path(parsed->path).extension();
                }
            }
            else
            {
                extension = Path(location).extension();
            }

            if (extension.startsWith('.'))
            {
                extension = extension.substring(1);
            }

            if (extension.isEmpty())
            {
                return makeError(String("Cannot determine file extension from location"));
            }

            return extension;
        }
    }

    using Console::CommandContext;
    using Console::CommandResult;
    using Console::ConsoleService;
    using Data::JsonWriteOptions;

    void registerDataCommands(ConsoleService& console)
    {
        auto root = console.commandsRoot();
        auto data = root.subcommand("data", "Data operations");

        // data type ...
        auto type = data.subcommand("type", "Type reflection tools");

        type
            .subcommand("list", "List data types registered in DataService")
            .flag('q', "qualified", "Show fully qualified names", false)
            .onInvoke(
                [](CommandContext const& invocation) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    bool showQualified = invocation.getFlag("qualified");

                    String filter;

                    if (!invocation.positionals.isEmpty())
                    {
                        filter = Mosaic::StringUtilities::toLower(invocation.positionals[0]);
                    }

                    auto& typeRegistry = TypeRegistry::get();
                    auto typeIds = dataService.getRegisteredDataTypes();
                    Vector<TypeDescriptor const*> all;

                    for (auto const& typeId : typeIds)
                    {
                        auto typeDescriptor = typeRegistry.findType(typeId);
                        if (typeDescriptor != nullptr)
                        {
                            all.append(typeDescriptor);
                        }
                    }

                    std::sort(
                        all.begin(), all.end(), [&](auto a, auto b)
                        {
                            return (showQualified ? a->qualifiedName : a->name) < (showQualified ? b->qualifiedName : b->name);
                        });

                    StringBuilder out;
                    out.appendLine("Registered Types:");

                    if (all.isEmpty())
                    {
                        out.appendLine("  (none)");
                        return CommandResult::makeSuccess(out.takeString());
                    }

                    for (auto const typeDescriptor : all)
                    {
                        String displayName = showQualified ? typeDescriptor->qualifiedName : typeDescriptor->name;
                        if (!filter.isEmpty())
                        {
                            String lower = Mosaic::StringUtilities::toLower(displayName);

                            if (lower.findFirstOf(filter) == String::InvalidIndex)
                            {
                                continue;
                            }
                        }

                        out.append("  ");
                        out.append(displayName);
                        out.appendLine();
                    }

                    return CommandResult::makeSuccess(out.takeString());
                });

        type
            .subcommand("view", "Show detailed information about a type")
            .flag('q', "qualified", "Show fully qualified names", false)
            .arg("type", "Qualified or unqualified type name", true)
            .onInvoke(
                [](CommandContext const& context) -> CommandResult
                {
                    bool showQualified = context.getFlag("qualified");
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data type view <type>");
                    }

                    String const& query = context.positionals[0];
                    TypeDescriptor const* typeDescriptor = TypeRegistry::get().findType(query);

                    if (typeDescriptor == nullptr)
                    {
                        Vector<TypeDescriptor const*> matches;
                        auto all = TypeRegistry::get().getAllTypes();
                        for (auto const t : all)
                        {
                            if (t->name == query || Mosaic::StringUtilities::equalsIgnoreCase(t->name, query))
                            {
                                matches.append(t);
                            }
                        }

                        if (matches.isEmpty())
                        {
                            return CommandResult::makeError(String("Type not found: ") + query);
                        }

                        if (matches.getCount() > 1)
                        {
                            StringBuilder err;
                            err.append("Ambiguous type '");
                            err.append(query);
                            err.appendLine("'. Candidates:");
                            for (auto const m : matches)
                            {
                                err.append("  ");
                                err.append(m->qualifiedName);
                                err.appendLine();
                            }
                            return CommandResult::makeError(err.takeString());
                        }
                        typeDescriptor = matches[0];
                    }

                    // Ensure this is a registered data type
                    bool isRegisteredDataType = false;

                    for (auto const& tid : dataService.getRegisteredDataTypes())
                    {
                        if (tid == typeDescriptor->typeId)
                        {
                            isRegisteredDataType = true;
                            break;
                        }
                    }

                    if (!isRegisteredDataType)
                    {
                        return CommandResult::makeError("Type is not a registered data type");
                    }

                    StringBuilder out;
                    out.append("Type Name: ");
                    out.append(showQualified ? typeDescriptor->qualifiedName : typeDescriptor->name);
                    out.appendLine();
                    out.appendFormat("Type ID: {}\n", static_cast<uint64>(typeDescriptor->typeId.value));

                    if (typeDescriptor->isEnum())
                    {
                        out.appendLine("Enum Values:");

                        if (typeDescriptor->enumValues.isEmpty())
                        {
                            out.appendLine("  (none)");
                        }
                        else
                        {
                            for (auto const& ev : typeDescriptor->enumValues)
                            {
                                out.append("  ");
                                out.append(ev.name);
                                out.append(" = ");
                                out.appendFormat("{}", ev.value);
                                out.appendLine();
                            }
                        }

                        out.appendLine();
                    }

                    out.appendLine("Attributes:");

                    if (typeDescriptor->attributes.isEmpty())
                    {
                        out.appendLine("  (none)");
                    }
                    else
                    {
                        for (auto const& [key, attr] : typeDescriptor->attributes)
                        {
                            out.append("  ");
                            out.append(key);
                            out.append(": ");
                            out.append(attr.getValueAsString());
                            out.appendLine();
                        }
                    }

                    out.appendLine("Fields:");

                    if (typeDescriptor->fields.isEmpty())
                    {
                        out.appendLine("  (none)");
                    }
                    else
                    {
                        for (auto const& f : typeDescriptor->fields)
                        {
                            String fieldType;

                            auto fd = TypeRegistry::get().findType(f.fieldTypeId);
                            if (fd != nullptr)
                            {
                                fieldType = showQualified ? fd->qualifiedName : fd->name;
                            }
                            else
                            {
                                fieldType = TypeRegistry::get().getTypeNameFromId(f.fieldTypeId);
                            }

                            out.append("  ");
                            out.append(f.name);
                            out.append(": ");
                            out.append(fieldType);
                            out.appendLine();

                            auto defAttr = AttributeHelpers::findAttribute(f.attributes, "Default");
                            if (defAttr != nullptr)
                            {
                                out.append("      Default: ");
                                out.append(defAttr->getValueAsString());
                                out.appendLine();
                            }
                        }
                    }

                    if (typeDescriptor->isClass())
                    {
                        out.appendLine("Properties:");

                        if (typeDescriptor->properties.isEmpty())
                        {
                            out.appendLine("  (none)");
                        }
                        else
                        {
                            for (auto const& propertyDescriptor : typeDescriptor->properties)
                            {
                                String propertyTypeName;
                                auto pd = TypeRegistry::get().findType(propertyDescriptor.propertyTypeId);
                                if (pd != nullptr)
                                {
                                    propertyTypeName = showQualified ? pd->qualifiedName : pd->name;
                                }
                                else
                                {
                                    propertyTypeName = TypeRegistry::get().getTypeNameFromId(propertyDescriptor.propertyTypeId);
                                }

                                out.append("  ");
                                out.append(propertyDescriptor.name);
                                out.append(": ");
                                out.append(propertyTypeName);

                                if (propertyDescriptor.isReadOnly)
                                {
                                    out.append(" (read-only)");
                                }

                                out.appendLine();
                            }
                        }
                    }

                    return CommandResult::makeSuccess(out.takeString());
                });

        // data encoder ...
        auto encoder = data.subcommand("encoder", "Encoder tools");
        encoder.subcommand("list", "List all encoders")
            .onInvoke(
                [](CommandContext const&) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    auto encoders = dataService.getAllEncoders();
                    Console::writeLine("Encoders:");

                    if (encoders.isEmpty())
                    {
                        Console::writeLine("  (none)");
                        return Console::CommandResult::makeSuccess();
                    }

                    Console::IndentScope scope;

                    for (auto const& encoderInfo : encoders)
                    {
                        String typeName = TypeRegistry::get().getTypeNameFromId(encoderInfo->types.isEmpty() ? Mosaic::TypeId::Invalid : encoderInfo->types.front().typeId);

                        String extensions;
                        for (auto const& t : encoderInfo->types)
                        {
                            if (!extensions.isEmpty())
                            {
                                extensions.append(", ");
                            }

                            extensions.append(t.extension.getExtension());
                        }

                        Console::write(encoderInfo->id);
                        Console::write(" -> ");
                        Console::write(typeName);
                        Console::write(" [");
                        Console::write(extensions);
                        Console::writeLine("]");
                    }

                    return Console::CommandResult::makeSuccess();
                });

        encoder
            .subcommand("view", "Show encoder details")
            .arg("encoder", "Encoder id", true)
            .onInvoke(
                [](CommandContext const& invocation) -> CommandResult
                {
                    if (invocation.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data encoder view <encoder>");
                    }

                    auto& dataService = getService<Data::DataService>();

                    String encoderId = invocation.positionals[0];
                    auto encoders = dataService.getAllEncoders();

                    Data::EncoderInfo const* match = nullptr;
                    for (auto const& encoderInfo : encoders)
                    {
                        if (encoderInfo->id == encoderId)
                        {
                            match = encoderInfo;
                            break;
                        }
                    }

                    if (match == nullptr)
                    {
                        return CommandResult::makeError(String("Encoder not found: ") + encoderId);
                    }

                    String typeName = TypeRegistry::get().getTypeNameFromId(match->types.isEmpty() ? Mosaic::TypeId::Invalid : match->types.front().typeId);

                    StringBuilder out;
                    out.append("Encoder: ");
                    out.append(match->id);
                    out.appendLine();
                    out.append("Type: ");
                    out.append(typeName);
                    out.appendLine();

                    out.appendLine("Extensions:");

                    if (match->types.isEmpty())
                    {
                        out.appendLine("  (none)");
                    }
                    else
                    {
                        for (auto const& extension : match->types)
                        {
                            out.append("  ");
                            out.append(extension.extension.getExtension());
                            out.appendLine();
                        }
                    }

                    return CommandResult::makeSuccess(out.takeString());
                });

        // data detect <location>
        data
            .subcommand("detect", "Detect data type for a path")
            .arg("location", "File path", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data detect <location>");
                    }

                    String location = context.positionals[0];

                    auto& dataService = getService<Data::DataService>();

                    auto inStream = FileStream::make(Path(location), FileMode::Read);

                    if (!inStream.isOpened())
                    {
                        return CommandResult::makeError(String("Cannot open: ") + location);
                    }

                    String ext = Path(location).extension();

                    if (ext.startsWith('.'))
                    {
                        ext = ext.substring(1);
                    }

                    Data::DataSource source;
                    source.stream = Mosaic::makeShared<FileStream>(std::move(inStream));

                    Vector<Data::DecoderInfo const*> candidates;

                    if (!ext.isEmpty())
                    {
                        candidates = dataService.getDecodersForExtension(ext);
                    }
                    if (candidates.isEmpty())
                    {
                        candidates = dataService.getAllDecoders();
                    }

                    Vector<Data::DataType> detected;

                    if (source.stream && source.stream->canSeek())
                    {
                        for (auto const* info : candidates)
                        {
                            if (!info->detector)
                            {
                                continue;
                            }

                            int64 pos = source.stream->getPosition();
                            auto result = info->detector(source);
                            source.stream->seek(pos, StreamSeekOrigin::Begin);

                            if (!result.hasValue())
                            {
                                continue;
                            }

                            Data::DataType const& t = result.getValue();
                            bool exists = false;
                            for (auto const& d : detected)
                            {
                                if (d.typeId == t.typeId)
                                {
                                    exists = true;
                                    break;
                                }
                            }
                            if (!exists)
                            {
                                detected.append(t);
                            }
                        }
                    }

                    Console::writeLine("Detected Types:");
                    Console::IndentScope scope;

                    if (detected.isEmpty())
                    {
                        Console::writeLine("(none)");
                        return Console::CommandResult::makeSuccess();
                    }
                    for (auto const& t : detected)
                    {
                        String name = TypeRegistry::get().getTypeNameFromId(t.typeId);
                        Console::write(name);
                        String e = t.extension.getExtension();
                        if (!e.isEmpty())
                        {
                            Console::write(" [");
                            Console::write(e);
                            Console::write("]");
                        }
                        Console::writeLine("");
                    }

                    return Console::CommandResult::makeSuccess();
                });

        encoder
            .subcommand("extension", "List encoders for a file extension")
            .arg("ext", "File extension", true)
            .onInvoke(
                [](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data encoder extension <ext>");
                    }

                    auto& dataService = getService<Data::DataService>();

                    String extension = context.positionals[0];

                    if (extension.startsWith('.'))
                    {
                        extension = extension.substring(1);
                    }

                    auto encoders = dataService.getAllEncoders();

                    Vector<Data::EncoderInfo const*> matches;
                    for (auto const& encoder : encoders)
                    {
                        for (auto const& encoderExtension : encoder->types)
                        {
                            if (encoderExtension.extension.getExtension() == extension)
                            {
                                matches.append(encoder);
                                break;
                            }
                        }
                    }

                    Console::writeLine("Encoders:");

                    if (matches.isEmpty())
                    {
                        Console::writeLine("  (none)");
                        return Console::CommandResult::makeSuccess();
                    }

                    Console::IndentScope scope;

                    for (auto const* encoder : matches)
                    {
                        String typeName = TypeRegistry::get().getTypeNameFromId(encoder->types.isEmpty() ? Mosaic::TypeId::Invalid : encoder->types.front().typeId);

                        Console::write(encoder->id);
                        Console::write(" -> ");
                        Console::writeLine(typeName);
                    }

                    return Console::CommandResult::makeSuccess();
                });

        // data decoder ...
        auto decoder = data.subcommand("decoder", "Decoder tools");
        decoder
            .subcommand("type", "List decoders for a data type (id or name)")
            .arg("type", "Qualified type name or numeric id", true)
            .onInvoke(
                [](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data decoder type <QualifiedTypeName|TypeId>");
                    }

                    auto& dataService = getService<Data::DataService>();

                    String arg = context.positionals[0];
                    TypeId typeId = TypeId::Invalid;

                    auto idOpt = StringUtilities::tryParseUInt64(arg);
                    if (idOpt.hasValue())
                    {
                        typeId = TypeId{*idOpt};
                    }
                    else
                    {
                        typeId = TypeRegistry::get().getTypeIdFromName(arg);
                    }

                    if (!typeId.isValid())
                    {
                        return CommandResult::makeError(String("Unknown type: ") + arg);
                    }

                    // Restrict to registered data types
                    bool allowed = false;

                    for (auto const& dataTypeId : dataService.getRegisteredDataTypes())
                    {
                        if (dataTypeId == typeId)
                        {
                            allowed = true;
                            break;
                        }
                    }

                    if (!allowed)
                    {
                        return CommandResult::makeError("Type is not a registered data type");
                    }

                    auto decoders = dataService.getDecodersForType(typeId);

                    Console::writeLine("Decoders:");

                    if (decoders.isEmpty())
                    {
                        Console::writeLine("  (none)");
                        return Console::CommandResult::makeSuccess();
                    }

                    Console::IndentScope scope;

                    for (auto const* decoder : decoders)
                    {
                        Console::write(decoder->id);
                        Console::write(" [");

                        bool first = true;
                        for (auto const& e : decoder->types)
                        {
                            if (!first)
                            {
                                Console::write(", ");
                            }

                            first = false;
                            Console::write(e.extension.getExtension());
                        }

                        Console::writeLine("]");
                    }

                    return Console::CommandResult::makeSuccess();
                });

        decoder
            .subcommand("extension", "List decoders for a file extension")
            .arg("ext", "File extension", true)
            .onInvoke(
                [](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data decoder extension <ext>");
                    }

                    auto& dataService = getService<Data::DataService>();

                    String extension = context.positionals[0];

                    if (extension.startsWith('.'))
                    {
                        extension = extension.substring(1);
                    }

                    auto decoders = dataService.getDecodersForExtension(extension);

                    Console::writeLine("Decoders:");

                    if (decoders.isEmpty())
                    {
                        Console::writeLine("  (none)");
                        return Console::CommandResult::makeSuccess();
                    }

                    Console::IndentScope scope;

                    for (auto const* decoder : decoders)
                    {
                        String typeName = TypeRegistry::get().getTypeNameFromId(decoder->types.isEmpty() ? Mosaic::TypeId::Invalid : decoder->types.front().typeId);
                        Console::write(decoder->id);
                        Console::write(" -> ");
                        Console::writeLine(typeName);
                    }

                    return Console::CommandResult::makeSuccess();
                });

        decoder
            .subcommand("find", "Find which decoder would be used for a location")
            .flag('c', "container", "Container resource id for archive entry path", true)
            .arg("location", "Path, URL, or entry path (when --container)", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data decoder find <location> [--container <id>]");
                    }

                    auto& dataService = getService<Data::DataService>();

                    String location = context.positionals[0];
                    String container = context.get<String>("container");

                    auto extensionResult = extractExtensionFromLocation(dataService, location, container);
                    if (extensionResult.isError())
                    {
                        return CommandResult::makeError(extensionResult.getError());
                    }

                    String extension = extensionResult.getValue();
                    auto decoders = dataService.getDecodersForExtension(extension);

                    if (decoders.isEmpty())
                    {
                        Console::writeLine("No decoder found for extension: .{}", extension);
                        return CommandResult::makeSuccess();
                    }

                    auto const* selectedDecoder = decoders.front();

                    Console::writeLine("Location: {}", location);
                    Console::writeLine("Extension: .{}", extension);
                    Console::writeLine("Selected decoder: {}", selectedDecoder->id);

                    if (decoders.getCount() > 1)
                    {
                        Console::writeLine("\nOther available decoders for this extension:");
                        Console::IndentScope scope;
                        for (usize i = 1; i < decoders.getCount(); ++i)
                        {
                            Console::writeLine("{}", decoders[i]->id);
                        }
                    }

                    if (!selectedDecoder->types.isEmpty())
                    {
                        String typeName = TypeRegistry::get().getTypeNameFromId(selectedDecoder->types.front().typeId);
                        Console::writeLine("\nDecodes to: {}", typeName);
                    }

                    return CommandResult::makeSuccess();
                });

        // data list (resources)
        data
            .subcommand("list", "List loaded resources")
            .flag('t', "tree", "Show as parent/child tree", false)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    Console::writeLine("Loaded Resources:");

                    auto resourceIds = dataService.getAllResources();
                    if (resourceIds.isEmpty())
                    {
                        Console::writeLine("  (none)");
                        return Console::CommandResult::makeSuccess();
                    }

                    Console::IndentScope scope;

                    auto renderLine = [&](uint64 id, int indent)
                    {
                        if (indent > 0)
                        {
                            Console::write(String(static_cast<usize>(indent * 2), ' '));
                        }
                        Console::write("#");
                        Console::write(StringUtilities::toString(static_cast<uint64>(id)));

                        auto decoderOpt = dataService.getResourceDecoder(id);
                        if (decoderOpt.hasValue() && decoderOpt.getValue() != nullptr)
                        {
                            TypeId t = decoderOpt.getValue()->getTypeId();
                            String typeName = TypeRegistry::get().getTypeNameFromId(t);
                            if (!typeName.isEmpty())
                            {
                                Console::write("  ");
                                Console::write(typeName);
                            }
                        }

                        if (auto locOpt = dataService.getResourceLocation(id))
                        {
                            auto const& loc = locOpt.getValue();
                            if (loc.kind == Data::ResourceKind::File)
                            {
                                auto const& f = std::get<Data::FileLocation>(loc.value);
                                Console::write("  ");
                                Console::write(f.absolutePath);
                            }
                            else if (loc.kind == Data::ResourceKind::Url)
                            {
                                auto const& u = std::get<Data::UrlLocation>(loc.value);
                                Console::write("  ");
                                Console::write(u.url);
                            }
                            else if (loc.kind == Data::ResourceKind::Archive)
                            {
                                auto const& a = std::get<Data::ArchiveLocation>(loc.value);
                                Console::write("  in #");
                                Console::write(StringUtilities::toString(static_cast<uint64>(a.baseResourceId)));
                                Console::write(" ");
                                Console::write(a.entryPath);
                            }
                        }
                        Console::writeLine("");
                    };

                    bool tree = context.getFlag("tree");

                    if (!tree)
                    {
                        for (auto id : resourceIds)
                        {
                            renderLine(id, 0);
                        }
                        return Console::CommandResult::makeSuccess();
                    }

                    Vector<uint64> roots;
                    for (auto id : resourceIds)
                    {
                        auto p = dataService.getParentResource(id);
                        if (!p.hasValue())
                        {
                            roots.append(id);
                        }
                    }
                    struct Node
                    {
                        uint64 id;
                        int depth;
                    };
                    for (auto r : roots)
                    {
                        Vector<Node> stack;
                        stack.append(Node{r, 0});
                        while (!stack.isEmpty())
                        {
                            Node cur = stack.back();
                            stack.resize(stack.getCount() - 1);
                            renderLine(cur.id, cur.depth);
                            auto kids = dataService.getChildResources(cur.id);
                            for (ssize_t i = static_cast<ssize_t>(kids.getCount()) - 1; i >= 0; --i)
                            {
                                stack.append(Node{kids[static_cast<usize>(i)], cur.depth + 1});
                            }
                        }
                    }

                    return Console::CommandResult::makeSuccess();
                });

        // data relations <id>
        auto relations = data.subcommand("relations", "Resource relationships");
        relations
            .subcommand("parents", "List parent(s) of a resource")
            .arg("id", "Resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data relations parents <id>");
                    }
                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }
                    auto& dataService = getService<Data::DataService>();
                    Console::writeLine("Parents:");
                    Console::IndentScope scope;
                    auto pid = dataService.getParentResource(*idOpt);

                    if (pid.hasValue())
                    {
                        auto renderLine = [&](uint64 id, int indent)
                        {
                            if (indent > 0)
                            {
                                Console::write(String(static_cast<usize>(indent * 2), ' '));
                            }
                            Console::write("#");
                            Console::write(StringUtilities::toString(static_cast<uint64>(id)));
                            auto decoderOpt = dataService.getResourceDecoder(id);
                            if (decoderOpt.hasValue() && decoderOpt.getValue() != nullptr)
                            {
                                TypeId t = decoderOpt.getValue()->getTypeId();
                                String typeName = TypeRegistry::get().getTypeNameFromId(t);
                                if (!typeName.isEmpty())
                                {
                                    Console::write("  ");
                                    Console::write(typeName);
                                }
                            }
                            if (auto locOpt = dataService.getResourceLocation(id))
                            {
                                auto const& loc = locOpt.getValue();
                                if (loc.kind == Data::ResourceKind::File)
                                {
                                    auto const& f = std::get<Data::FileLocation>(loc.value);
                                    Console::write("  ");
                                    Console::write(f.absolutePath);
                                }
                                else if (loc.kind == Data::ResourceKind::Url)
                                {
                                    auto const& u = std::get<Data::UrlLocation>(loc.value);
                                    Console::write("  ");
                                    Console::write(u.url);
                                }
                                else if (loc.kind == Data::ResourceKind::Archive)
                                {
                                    auto const& a = std::get<Data::ArchiveLocation>(loc.value);
                                    Console::write("  in #");
                                    Console::write(StringUtilities::toString(static_cast<uint64>(a.baseResourceId)));
                                    Console::write(" ");
                                    Console::write(a.entryPath);
                                }
                            }
                            Console::writeLine("");
                        };
                        renderLine(*pid, 0);
                    }
                    else
                    {
                        Console::writeLine("(none)");
                    }
                    return CommandResult::makeSuccess();
                });

        relations
            .subcommand("children", "List children of a resource")
            .flag('a', "all", "Show full descendant hierarchy", false)
            .arg("id", "Resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data relations children <id>");
                    }
                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }
                    auto& dataService = getService<Data::DataService>();
                    bool showAll = context.getFlag("all");
                    Console::writeLine("Children:");
                    Console::IndentScope scope;
                    auto renderLine = [&](uint64 id, int indent)
                    {
                        if (indent > 0)
                        {
                            Console::write(String(static_cast<usize>(indent * 2), ' '));
                        }
                        Console::write("#");
                        Console::write(StringUtilities::toString(static_cast<uint64>(id)));
                        auto decoderOpt = dataService.getResourceDecoder(id);
                        if (decoderOpt.hasValue() && decoderOpt.getValue() != nullptr)
                        {
                            TypeId t = decoderOpt.getValue()->getTypeId();
                            String typeName = TypeRegistry::get().getTypeNameFromId(t);
                            if (!typeName.isEmpty())
                            {
                                Console::write("  ");
                                Console::write(typeName);
                            }
                        }
                        if (auto locOpt = dataService.getResourceLocation(id))
                        {
                            auto const& loc = locOpt.getValue();
                            if (loc.kind == Data::ResourceKind::File)
                            {
                                auto const& f = std::get<Data::FileLocation>(loc.value);
                                Console::write("  ");
                                Console::write(f.absolutePath);
                            }
                            else if (loc.kind == Data::ResourceKind::Url)
                            {
                                auto const& u = std::get<Data::UrlLocation>(loc.value);
                                Console::write("  ");
                                Console::write(u.url);
                            }
                            else if (loc.kind == Data::ResourceKind::Archive)
                            {
                                auto const& a = std::get<Data::ArchiveLocation>(loc.value);
                                Console::write("  in #");
                                Console::write(StringUtilities::toString(static_cast<uint64>(a.baseResourceId)));
                                Console::write(" ");
                                Console::write(a.entryPath);
                            }
                        }
                        Console::writeLine("");
                    };

                    if (!showAll)
                    {
                        auto kids = dataService.getChildResources(*idOpt);
                        if (kids.isEmpty())
                        {
                            Console::writeLine("(none)");
                        }
                        else
                        {
                            for (auto k : kids)
                            {
                                renderLine(k, 0);
                            }
                        }
                    }
                    else
                    {
                        // DFS
                        struct Node
                        {
                            uint64 id;
                            int depth;
                        };
                        Vector<Node> stack;
                        stack.append(Node{*idOpt, 0});
                        usize printed = 0;
                        while (!stack.isEmpty())
                        {
                            Node cur = stack.back();
                            stack.resize(stack.getCount() - 1);
                            auto kids = dataService.getChildResources(cur.id);
                            for (auto k : kids)
                            {
                                renderLine(k, cur.depth + 1);
                                printed++;
                                stack.append(Node{k, cur.depth + 1});
                            }
                        }
                        if (printed == 0)
                        {
                            Console::writeLine("(none)");
                        }
                    }
                    return CommandResult::makeSuccess();
                });

        // data close <id>
        data
            .subcommand("close", "Close a loaded resource")
            .flag('f', "force", "Force close without confirmation", false)
            .arg("id", "Resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data close <id>");
                    }

                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }

                    auto& dataService = getService<Data::DataService>();
                    bool force = context.getFlag("force");

                    // Compute dependent count (descendants)
                    usize dependentCount = 0;
                    {
                        struct Node
                        {
                            uint64 id;
                        };
                        Vector<Node> stack;
                        stack.append(Node{*idOpt});
                        while (!stack.isEmpty())
                        {
                            Node cur = stack.back();
                            stack.resize(stack.getCount() - 1);
                            auto kids = dataService.getChildResources(cur.id);
                            for (auto k : kids)
                            {
                                dependentCount++;
                                stack.append(Node{k});
                            }
                        }
                    }

                    if (dependentCount > 0 && !force)
                    {
                        // In script mode, require --force
                        if (console.isScriptMode())
                        {
                            return CommandResult::makeError("Resource has dependents; use --force");
                        }

                        // Interactive: show dependents and confirm
                        Console::writeLine("Children:");
                        {
                            Console::IndentScope scope;
                            // DFS print
                            struct NodeP
                            {
                                uint64 id;
                                int depth;
                            };
                            Vector<NodeP> stack;
                            stack.append(NodeP{*idOpt, 0});
                            while (!stack.isEmpty())
                            {
                                NodeP cur = stack.back();
                                stack.resize(stack.getCount() - 1);
                                auto kids = dataService.getChildResources(cur.id);
                                for (auto k : kids)
                                {
                                    String line;
                                    if (cur.depth + 1 > 0)
                                    {
                                        Console::write(String(static_cast<usize>((cur.depth + 1) * 2), ' '));
                                    }
                                    Console::writeLine(StringUtilities::toString(static_cast<uint64>(k)));
                                    stack.append(NodeP{k, cur.depth + 1});
                                }
                            }
                        }

                        String prompt;
                        prompt.append("Close #");
                        prompt.append(StringUtilities::toString(static_cast<uint64>(*idOpt)));
                        prompt.append(" and its ");
                        prompt.append(StringUtilities::toString(static_cast<uint64>(dependentCount)));
                        prompt.append(" dependents?");
                        bool ok = console.confirm(prompt, true);
                        if (!ok)
                        {
                            return CommandResult::makeSuccess("Cancelled");
                        }
                    }

                    bool result = dataService.closeResource(*idOpt);
                    return result ? CommandResult::makeSuccess("Closed #{}", *idOpt)
                                  : CommandResult::makeError("Resource not found");
                });

        // data close-all
        data
            .subcommand("close-all", "Close all loaded resources")
            .onInvoke(
                [&](CommandContext const&) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    auto resourceIds = dataService.getAllResources();

                    usize closed = 0;
                    for (auto id : resourceIds)
                    {
                        if (dataService.closeResource(id))
                        {
                            ++closed;
                        }
                    }

                    return CommandResult::makeSuccess("Closed {} resources", closed);
                });

        // data decode <location> [--container <id>] [--decoder <id>]
        data
            .subcommand("decode", "Decode data from a location (file path or URL)")
            .flag('c', "container", "Container resource id for archive entry path", true)
            .flag('d', "decoder", "Decoder id to use", true)
            .arg("location", "Path, URL, or entry path (when --container)", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data decode <location> [--container <id>] [--decoder <id>]");
                    }

                    auto& dataService = getService<Data::DataService>();

                    String location = context.positionals[0];
                    String container = context.get<String>("container");
                    String decoderIdStr = context.get<String>("decoder");

                    Data::ResourceLocation resourceLocation;

                    if (!container.isEmpty())
                    {
                        auto containerId = StringUtilities::tryParseUInt64(container);
                        if (!containerId.hasValue())
                        {
                            return CommandResult::makeError("Invalid container id");
                        }

                        // Validate the base resource is an archive before attempting to open
                        auto containerDecoder = dataService.getResourceDecoder(containerId.getValue());
                        if (!containerDecoder.hasValue())
                        {
                            return CommandResult::makeError("Container not found");
                        }

                        auto archive = dynamic_cast<ArchiveDecoder*>(containerDecoder.getValue());
                        if (archive == nullptr)
                        {
                            return CommandResult::makeError("Container is not an archive");
                        }

                        resourceLocation.kind = Data::ResourceKind::Archive;
                        resourceLocation.value = Data::ArchiveLocation{containerId.getValue(), location};
                    }
                    else if (Network::UrlUtilities::isValid(location))
                    {
                        resourceLocation.kind = Data::ResourceKind::Url;
                        resourceLocation.value = Data::UrlLocation{location};
                    }
                    else
                    {
                        resourceLocation.kind = Data::ResourceKind::File;
                        resourceLocation.value = Data::FileLocation{location};
                    }

                    Optional<String> decoderIdOpt;
                    if (!decoderIdStr.isEmpty())
                    {
                        auto const* decoderInfo = dataService.getDecoder(decoderIdStr);
                        if (decoderInfo == nullptr)
                        {
                            return CommandResult::makeError("Invalid decoder id: {}", decoderIdStr);
                        }
                        decoderIdOpt = decoderIdStr;
                    }

                    Console::ConsoleSpinner spinner("Loading resource...");
                    spinner.start();

                    auto future = dataService.openResourceAsync(resourceLocation, decoderIdOpt);

                    while (future.wait_for(std::chrono::milliseconds(50)) != std::future_status::ready)
                    {
                        spinner.update();
                    }

                    auto resourceIdResult = future.get();

                    if (resourceIdResult.isError())
                    {
                        spinner.stop("Failed to load resource");
                    }
                    else
                    {
                        auto resourceId = resourceIdResult.getValue();
                        auto decoderOption = dataService.getResourceDecoder(resourceId);
                        bool wasCached = decoderOption.hasValue() && decoderOption.getValue()->getData() != nullptr;
                        spinner.stop(wasCached ? "Using cached resource" : "Resource loaded");
                    }

                    if (resourceIdResult.isError())
                    {
                        return CommandResult::makeError(
                            "Cannot open: {} ({})",
                            location,
                            Data::dataServiceErrorToString(resourceIdResult.getError()));
                    }

                    auto resourceId = resourceIdResult.getValue();

                    auto decoderOption = dataService.getResourceDecoder(resourceId);
                    if (!decoderOption.hasValue())
                    {
                        return CommandResult::makeError("Decoder unavailable");
                    }

                    auto decoder = decoderOption.getValue();
                    TypeId typeId = decoder->getTypeId();

                    auto typeDescriptor = TypeRegistry::get().findType(typeId);
                    if (typeDescriptor == nullptr)
                    {
                        return CommandResult::makeError("Unknown data type");
                    }

                    Console::writeLine(
                        "Loaded Resource: {} ({} using {})",
                        resourceId,
                        typeDescriptor->name,
                        decoder->getDecoderId());

                    return Console::CommandResult::makeSuccess();
                });

        // data encode <id> <outPath> [--ext <ext>] [--option k=v]... [--options json]
        data
            .subcommand("encode", "Encode a resource to a file")
            .flag('x', "ext", "Target file extension (overrides path extension)", true)
            .flag('\0', "option", "Encode option key=value (repeatable)", true)
            .flag('\0', "options", "Encode options as JSON object", true)
            .arg("id", "Resource id", true)
            .arg("path", "Output file path", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.getCount() < 2)
                    {
                        return CommandResult::makeError("Usage: data encode <id> <outPath> [--ext <ext>]");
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

                    String outPath = context.positionals[1];
                    String extFlag;

                    auto fit = context.flags.find("ext");

                    if (fit != context.flags.end())
                    {
                        extFlag = fit->second;
                    }

                    String ext = extFlag;

                    if (ext.isEmpty())
                    {
                        ext = Path(outPath).extension();
                    }

                    if (ext.startsWith('.'))
                    {
                        ext = ext.substring(1);
                    }

                    // Generic serializer for now via type info
                    auto* decoder = decoderOpt.getValue();
                    TypeId typeId = decoder->getTypeId();
                    auto typeDescriptor = TypeRegistry::get().findType(typeId);

                    if (typeDescriptor == nullptr)
                    {
                        return CommandResult::makeError("Unknown data type");
                    }

                    auto outStream = FileStream::make(Path(outPath), FileMode::Truncate);

                    if (!outStream.isOpened())
                    {
                        return CommandResult::makeError(String("Cannot open for write: ") + outPath);
                    }

                    {
                        // Select encoder by type and extension
                        Data::DataType targetType{typeId, Data::FileExtension{ext}};
                        auto encoder = dataService.createEncoderForTypeAndExtension(targetType, ext);
                        if (encoder == nullptr)
                        {
                            return CommandResult::makeError(String("No encoder found for extension: ") + ext);
                        }

                        Data::FileExtension outExt(ext);

                        // Parse --options JSON (lower precedence) and --option k=v (higher precedence) via DataService
                        HashMap<String, Data::EncodingOptionValue> optionMap;
                        if (auto iter = context.flags.find("options"); iter != context.flags.end() && !iter->second.isEmpty())
                        {
                            auto parsed = dataService.parseEncodingOptionsJson(iter->second);

                            if (parsed.isError())
                            {
                                return CommandResult::makeError(parsed.getError());
                            }

                            for (auto const& kv : parsed.getValue())
                            {
                                optionMap[kv.first] = kv.second;
                            }
                        }

                        for (auto const& [k, v] : context.flags)
                        {
                            if (k == "option")
                            {
                                if (v.isEmpty())
                                {
                                    continue;
                                }

                                auto eq = v.findFirst("=");
                                if (eq == String::InvalidIndex)
                                {
                                    return CommandResult::makeError("--option must be in key=value form");
                                }

                                String key = v.substring(0, eq);
                                String val = v.substring(eq + 1);
                                auto applied = dataService.applyEncodingOption(key, val, optionMap);
                                if (applied.isError())
                                {
                                    return CommandResult::makeError(applied.getError());
                                }
                            }
                        }

                        Data::EncodingContext encodingContext{
                            .type = targetType,
                            .decoder = decoder,
                            .stream = &outStream,
                            .extension = outExt,
                            .options = std::move(optionMap),
                        };
                        auto toMessage = [](Data::EncoderError error) -> String
                        {
                            switch (error)
                            {
                                case Data::EncoderError::InvalidInput:
                                    return "Invalid input";
                                case Data::EncoderError::InvalidOption:
                                    return "Invalid encoding option";
                                case Data::EncoderError::IoError:
                                    return "I/O error";
                                case Data::EncoderError::NotSupported:
                                    return "Not supported";
                                case Data::EncoderError::OutOfMemory:
                                    return "Out of memory";
                                default:
                                    return "Unknown encoder error";
                            }
                        };

                        auto initResult = encoder->initialize(encodingContext);
                        if (initResult.isError())
                        {
                            return CommandResult::makeError(toMessage(initResult.getError()));
                        }

                        auto encodeResult = encoder->encode();
                        encoder->finalize();

                        if (encodeResult.isError())
                        {
                            return CommandResult::makeError(toMessage(encodeResult.getError()));
                        }

                        return CommandResult::makeSuccess(String("Wrote ") + outPath);
                    }
                });

        // data dispose <id>
        data
            .subcommand("dispose", "Close a resource")
            .arg("id", "Resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data dispose <id>");
                    }

                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }

                    bool result = dataService.closeResource(*idOpt);
                    return result ? CommandResult{true, "Closed resource", ""}
                                  : CommandResult{false, "", "Resource not found"};
                });

        // data view <id>
        data
            .subcommand("view", "View a resource summary and details")
            .flag('t', "types", "Show type information", false)
            .arg("id", "Resource id", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data view <id>");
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

                    auto* decoder = decoderOpt.getValue();
                    auto typeDescriptor = TypeRegistry::get().findType(decoder->getTypeId());

                    if (typeDescriptor == nullptr)
                    {
                        return CommandResult::makeError("Unknown data type");
                    }

                    Data::ConsoleWriteOptions options;
                    options.showTypes = context.getFlag("types");
                    options.showSections = false;

                    Data::renderObjectToConsole(typeDescriptor, decoder->getData(), options);

                    return CommandResult::makeSuccess();
                });

        // data set <id> <path> <value>
        data
            .subcommand("set", "Set a primitive value at a path; supports Optional nil")
            .arg("id", "Handle id", true)
            .arg("path", "Property path", true)
            .arg("value", "Value or 'nil'", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.getCount() < 3)
                    {
                        return CommandResult::makeError("Usage: data set <id> <path> <value>");
                    }

                    auto& dataService = getService<Data::DataService>();

                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }
                    uint64 id = *idOpt;

                    void* rootPtr = nullptr;
                    TypeDescriptor const* rootType = nullptr;

                    auto decoderOpt = dataService.getResourceDecoder(id);
                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Handle not found");
                    }
                    auto* decoder = decoderOpt.getValue();
                    TypeId typeId = decoder->getTypeId();
                    rootType = TypeRegistry::get().findType(typeId);
                    if (!rootType)
                    {
                        return CommandResult::makeError("Unknown data type");
                    }
                    rootPtr = const_cast<void*>(decoder->getData());

                    if (rootPtr == nullptr)
                    {
                        return CommandResult::makeError("No data");
                    }

                    String pathStr = context.positionals[1];
                    PropertyPath path = parsePropertyPath(pathStr);

                    // Resolve path manually to obtain mutable pointer for fields or property descriptor for properties
                    TypeDescriptor const* currentType = rootType;
                    void* currentPtr = rootPtr;
                    void* targetPtr = nullptr;
                    TypeDescriptor const* targetType = nullptr;
                    PropertyDescriptor const* targetProperty = nullptr;
                    void* targetOwnerPtr = nullptr;

                    for (auto const& seg : path.segments)
                    {
                        if (!currentType || !currentPtr)
                        {
                            return CommandResult::makeError("Path not found");
                        }

                        if (seg.kind == PropertyPathSegment::Kind::Field)
                        {
                            auto field = currentType->findField(seg.name);
                            if (!field)
                            {
                                for (auto const& f : currentType->fields)
                                {
                                    if (StringUtilities::equalsIgnoreCase(f.name, seg.name))
                                    {
                                        field = const_cast<FieldDescriptor*>(&f);
                                        break;
                                    }
                                }
                            }
                            if (field)
                            {
                                currentPtr = field->getRawPtr(currentPtr);
                                currentType = TypeRegistry::get().findType(field->fieldTypeId);
                            }
                            else
                            {
                                auto prop = currentType->findProperty(seg.name);
                                if (!prop)
                                {
                                    for (auto const& p : currentType->properties)
                                    {
                                        if (StringUtilities::equalsIgnoreCase(p.name, seg.name))
                                        {
                                            prop = const_cast<PropertyDescriptor*>(&p);
                                            break;
                                        }
                                    }
                                }
                                if (!prop || !prop->getter)
                                {
                                    return CommandResult::makeError("Path not found");
                                }
                                currentPtr = const_cast<void*>(prop->getter(currentPtr));
                                currentType = TypeRegistry::get().findType(prop->propertyTypeId);
                            }
                        }
                        else if (seg.kind == PropertyPathSegment::Kind::Property)
                        {
                            auto prop = currentType->findProperty(seg.name);
                            if (!prop)
                            {
                                for (auto const& p : currentType->properties)
                                {
                                    if (StringUtilities::equalsIgnoreCase(p.name, seg.name))
                                    {
                                        prop = const_cast<PropertyDescriptor*>(&p);
                                        break;
                                    }
                                }
                            }
                            if (!prop)
                            {
                                return CommandResult::makeError("Path not found");
                            }
                            targetProperty = prop;
                            targetOwnerPtr = currentPtr;
                            currentPtr = const_cast<void*>(prop->getter(currentPtr));
                            currentType = TypeRegistry::get().findType(prop->propertyTypeId);
                        }
                        else
                        {
                            return CommandResult::makeError("Unsupported path segment");
                        }

                        if (seg.index.hasValue())
                        {
                            if (!currentType || !currentType->isVector())
                            {
                                return CommandResult::makeError("Index on non-vector");
                            }
                            usize idx = *seg.index;
                            void* elem = currentType->getVectorElementPointer(currentPtr, idx);
                            if (!elem)
                            {
                                return CommandResult::makeError("Index out of range");
                            }
                            TypeId elemTypeId = currentType->vectorElementTypeId;
                            currentType = TypeRegistry::get().findType(elemTypeId);
                            currentPtr = elem;
                        }
                    }

                    targetPtr = currentPtr;
                    targetType = currentType;

                    if (!targetType)
                    {
                        return CommandResult::makeError("Path not found");
                    }

                    String valueStr = context.positionals[2];

                    auto setScalar = [&](TypeDescriptor const* typeDesc, void* ptr, String const& in) -> bool
                    {
                        if (typeDesc == nullptr || ptr == nullptr)
                        {
                            return false;
                        }
                        if (typeDesc->isEnum())
                        {
                            if (auto ev = TypeRegistry::get().enumStringToValue(typeDesc->typeId, in); ev.hasValue())
                            {
                                switch (typeDesc->size)
                                {
                                    case 1:
                                        *static_cast<int8_t*>(ptr) = static_cast<int8_t>(*ev);
                                        return true;
                                    case 2:
                                        *static_cast<int16_t*>(ptr) = static_cast<int16_t>(*ev);
                                        return true;
                                    case 4:
                                        *static_cast<int32_t*>(ptr) = static_cast<int32_t>(*ev);
                                        return true;
                                    case 8:
                                        *static_cast<int64_t*>(ptr) = static_cast<int64_t>(*ev);
                                        return true;
                                    default:
                                        return false;
                                }
                            }
                            // Fallback: integer
                            auto iv = StringUtilities::tryParseInt64(in);
                            if (iv.hasValue())
                            {
                                switch (typeDesc->size)
                                {
                                    case 1:
                                        *static_cast<int8_t*>(ptr) = static_cast<int8_t>(*iv);
                                        return true;
                                    case 2:
                                        *static_cast<int16_t*>(ptr) = static_cast<int16_t>(*iv);
                                        return true;
                                    case 4:
                                        *static_cast<int32_t*>(ptr) = static_cast<int32_t>(*iv);
                                        return true;
                                    case 8:
                                        *static_cast<int64_t*>(ptr) = static_cast<int64_t>(*iv);
                                        return true;
                                    default:
                                        return false;
                                }
                            }
                            return false;
                        }
                        if (typeDesc->typeId == MOSAIC_TYPE_ID(bool))
                        {
                            String lower = StringUtilities::toLower(in);
                            if (lower == "true" || lower == "1")
                            {
                                *static_cast<bool*>(ptr) = true;
                                return true;
                            }
                            if (lower == "false" || lower == "0")
                            {
                                *static_cast<bool*>(ptr) = false;
                                return true;
                            }
                            return false;
                        }
                        if (typeDesc->typeId == MOSAIC_TYPE_ID(String))
                        {
                            *static_cast<String*>(ptr) = in;
                            return true;
                        }
                        if (typeDesc->typeId == MOSAIC_TYPE_ID(float))
                        {
                            if (auto dv = StringUtilities::tryParseDouble(in))
                            {
                                *static_cast<float*>(ptr) = static_cast<float>(*dv);
                                return true;
                            }
                            return false;
                        }
                        if (typeDesc->typeId == MOSAIC_TYPE_ID(double))
                        {
                            if (auto dv = StringUtilities::tryParseDouble(in))
                            {
                                *static_cast<double*>(ptr) = *dv;
                                return true;
                            }
                            return false;
                        }
                        if (auto iv = StringUtilities::tryParseInt64(in))
                        {
                            switch (typeDesc->size)
                            {
                                case 1:
                                    *static_cast<int8_t*>(ptr) = static_cast<int8_t>(*iv);
                                    return true;
                                case 2:
                                    *static_cast<int16_t*>(ptr) = static_cast<int16_t>(*iv);
                                    return true;
                                case 4:
                                    *static_cast<int32_t*>(ptr) = static_cast<int32_t>(*iv);
                                    return true;
                                case 8:
                                    *static_cast<int64_t*>(ptr) = static_cast<int64_t>(*iv);
                                    return true;
                                default:
                                    return false;
                            }
                        }
                        if (auto dv = StringUtilities::tryParseDouble(in))
                        {
                            if (typeDesc->size == sizeof(double))
                            {
                                *static_cast<double*>(ptr) = *dv;
                                return true;
                            }
                            if (typeDesc->size == sizeof(float))
                            {
                                *static_cast<float*>(ptr) = static_cast<float>(*dv);
                                return true;
                            }
                        }
                        return false;
                    };

                    // Optional handling: allow 'nil' to clear
                    bool isOptional = targetType->name.contains("Optional<") || targetType->qualifiedName.contains("Ark::Option<") || targetType->qualifiedName.contains("std::optional<");

                    if (isOptional)
                    {
                        String lower = StringUtilities::toLower(valueStr);
                        if (lower == "nil")
                        {
                            // Reset by copying default-constructed instance
                            void* tmp = targetType->createInstance();
                            if (!tmp)
                            {
                                return CommandResult::makeError("Cannot reset optional");
                            }
                            std::memcpy(targetPtr, tmp, targetType->size);
                            targetType->destroyInstance(tmp);
                            return CommandResult::makeSuccess("OK");
                        }
                        return CommandResult::makeError("Setting Optional value not supported yet");
                    }

                    // Property setter path
                    if (targetProperty != nullptr && targetOwnerPtr != nullptr)
                    {
                        if (!targetProperty->canWrite())
                        {
                            return CommandResult::makeError("Property is read-only");
                        }
                        // Build a temporary value of the property type
                        auto propType = targetType;
                        void* tmp = propType->createInstance();
                        if (!tmp)
                        {
                            return CommandResult::makeError("Cannot create value");
                        }
                        bool ok = setScalar(propType, tmp, valueStr);
                        if (ok && targetProperty->setter)
                        {
                            ok = targetProperty->setter(targetOwnerPtr, tmp);
                        }
                        propType->destroyInstance(tmp);
                        return ok ? CommandResult::makeSuccess("OK") : CommandResult::makeError("Failed to set value");
                    }

                    // Direct field write
                    bool ok = setScalar(targetType, targetPtr, valueStr);
                    return ok ? CommandResult::makeSuccess("OK") : CommandResult::makeError("Failed to set value");
                });

        // data get <id> [path] [--hex|-handle] [--HEX|-H] [--bin]
        data
            .subcommand("get", "Get value from a handle via property path")
            .flag('h', "hex", "Render bytes as hex", false)
            .flag('H', "HEX", "Render bytes as hex (uppercase)", false)
            .flag('b', "bin", "Render bytes as binary output", false)
            .flag('j', "json", "Render value or object as JSON", false)
            .arg("id", "Handle id", true)
            .arg("path", "Property path", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.getCount() < 2)
                    {
                        return CommandResult::makeError("Usage: data get <id> <path> [--hex] [--HEX] [--bin]");
                    }

                    auto& dataService = getService<Data::DataService>();

                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid id");
                    }
                    uint64 id = *idOpt;

                    // Prefer legacy handle if present, otherwise use resource decoder
                    void const* payloadPtr = nullptr;
                    TypeDescriptor const* typeDescriptor = nullptr;

                    auto decoderOpt = dataService.getResourceDecoder(id);
                    if (!decoderOpt.hasValue() || decoderOpt.getValue() == nullptr)
                    {
                        return CommandResult::makeError("Handle not found");
                    }
                    auto* decoder = decoderOpt.getValue();
                    TypeId typeId = decoder->getTypeId();
                    typeDescriptor = TypeRegistry::get().findType(typeId);
                    if (typeDescriptor == nullptr)
                    {
                        return CommandResult::makeError("Unknown data type");
                    }
                    payloadPtr = decoder->getData();

                    if (payloadPtr == nullptr)
                    {
                        return CommandResult::makeError("No data");
                    }

                    bool asJson = context.getFlag("json");

                    String pathStr = context.positionals[1];
                    PropertyPath path = parsePropertyPath(pathStr);
                    InstancePathResult r;

                    if (!resolveInstancePath(typeDescriptor, payloadPtr, path, r))
                    {
                        return CommandResult::makeError("Path not found");
                    }

                    if (r.valueType == nullptr || r.valuePtr == nullptr)
                    {
                        return CommandResult::makeError("No value");
                    }

                    bool hex = context.getFlag("hex");
                    bool hexUpper = context.getFlag("HEX");
                    bool bin = context.getFlag("bin");

                    if (asJson)
                    {
                        Data::JsonWriteOptions options;
                        auto result = Data::serializeValueToJsonString(r.valueType, r.valuePtr, options);
                        if (result.hasValue())
                        {
                            return CommandResult::makeSuccess(result.getValue());
                        }
                        return CommandResult::makeError(result.getError());
                    }

                    bool hexAny = (hex || hexUpper);

                    if (hexAny && bin)
                    {
                        return CommandResult::makeError("Cannot combine --hex and --bin");
                    }

                    StringBuilder out;
                    // Vector<uint8> special handling
                    if (r.valueType->isVector() && r.valueType->vectorElementTypeId == MOSAIC_TYPE_ID(uint8))
                    {
                        // Default: Base64 unless hex/bin requested
                        if (!hexAny && !bin)
                        {
                            String s = Data::encodeVectorUint8ToBase64(r.valueType, r.valuePtr);
                            return CommandResult::makeSuccess(s);
                        }

                        usize count = r.valueType->getVectorSize(r.valuePtr);
                        usize limit = (count > 100) ? 100 : count;
                        for (usize i = 0; i < limit; ++i)
                        {
                            void const* elem = r.valueType->getVectorElementPointer(r.valuePtr, i);
                            uint8 v = (elem != nullptr) ? *static_cast<uint8 const*>(elem) : 0;

                            if (i > 0)
                            {
                                out.append(" ");
                            }

                            if (hexAny)
                            {
                                if (hexUpper)
                                {
                                    out.appendFormat("{:02X}", v);
                                }
                                else
                                {
                                    out.appendFormat("{:02x}", v);
                                }
                            }
                            else if (bin)
                            {
                                out.appendFormat("{:08b}", v);
                            }
                            else
                            {
                                out.appendFormat("{}", static_cast<unsigned>(v));
                            }
                        }

                        if (count > limit)
                        {
                            out.append(" ...");
                        }

                        return CommandResult::makeSuccess(out.takeString());
                    }

                    // Scalar/other types: reuse value console renderer
                    Console::write("");

                    Data::renderValueToConsole(r.valueType, r.valuePtr);
                    Console::writeLine();

                    return CommandResult::makeSuccess();
                });

        decoder
            .subcommand("list", "List all decoders")
            .onInvoke(
                [](CommandContext const&) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    auto all = dataService.getAllDecoders();
                    Console::writeLine("Decoders:");

                    if (all.isEmpty())
                    {
                        Console::writeLine("  (none)");
                        return Console::CommandResult::makeSuccess();
                    }

                    Console::IndentScope scope;

                    for (auto const decoderInfo : all)
                    {
                        String typeName = TypeRegistry::get().getTypeNameFromId(decoderInfo->types.isEmpty() ? Mosaic::TypeId::Invalid : decoderInfo->types.front().typeId);
                        String extensions;

                        for (auto const& ext : decoderInfo->types)
                        {
                            if (!extensions.isEmpty())
                            {
                                extensions.append(", ");
                            }

                            extensions.append(ext.extension.getExtension());
                        }

                        Console::write(decoderInfo->id);
                        Console::write(" -> ");
                        Console::write(typeName);
                        Console::write(" [");
                        Console::write(extensions);
                        Console::writeLine("]");
                    }

                    return Console::CommandResult::makeSuccess();
                });

        decoder.subcommand("view", "Show decoder details")
            .arg("decoder", "Decoder id", true)
            .onInvoke(
                [](CommandContext const& invocation) -> CommandResult
                {
                    if (invocation.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: data decoder view <decoder>");
                    }

                    auto& dataService = getService<Data::DataService>();

                    String decoderId = invocation.positionals[0];
                    auto decoderInfo = dataService.getDecoder(decoderId);

                    if (decoderInfo == nullptr)
                    {
                        return CommandResult::makeError(String("Decoder not found: ") + decoderId);
                    }

                    StringBuilder out;
                    String typeName = TypeRegistry::get().getTypeNameFromId(decoderInfo->types.isEmpty() ? Mosaic::TypeId::Invalid : decoderInfo->types.front().typeId);
                    out.append("Decoder: ");
                    out.append(decoderInfo->id);
                    out.appendLine();
                    out.append("Type: ");
                    out.append(typeName);
                    out.appendLine();

                    out.appendLine("Extensions:");

                    if (decoderInfo->types.isEmpty())
                    {
                        out.appendLine("  (none)");
                    }
                    else
                    {
                        for (auto const& ext : decoderInfo->types)
                        {
                            out.append("  ");
                            out.append(ext.extension.getExtension());
                            out.appendLine();
                        }
                    }

                    return CommandResult::makeSuccess(out.takeString());
                });

        // data write <id> <file> [--json]
        data
            .subcommand("write", "Write a handle to a file (JSON or raw bytes)")
            .flag('j', "json", "Write as JSON", false)
            .flag('n', "no-encoding", "When --json, write byte vectors as arrays (no base64)", false)
            .arg("id", "Handle id", true)
            .arg("file", "Output file path", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    auto& dataService = getService<Data::DataService>();

                    if (context.positionals.getCount() < 2)
                    {
                        return CommandResult::makeError("Usage: data write <id> <file> [--json]");
                    }
                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid handle id");
                    }
                    uint64 id = *idOpt;
                    auto handle = dataService.getHandle(id);

                    if (!handle)
                    {
                        return CommandResult::makeError("Handle not found");
                    }
                    String filePath = context.positionals[1];
                    bool asJson = context.getFlag("json");
                    auto typeDescriptor = TypeRegistry::get().findType(handle->getType().typeId);

                    if (typeDescriptor == nullptr)
                    {
                        return CommandResult::makeError("Unknown data type");
                    }

                    if (asJson)
                    {
                        auto outStream = FileStream::make(Path(filePath), FileMode::Truncate);
                        if (!outStream.isOpened())
                        {
                            return CommandResult::makeError(String("Cannot open for write: ") + filePath);
                        }

                        Data::JsonWriteOptions options;
                        options.useBase64 = !context.getFlag("no-encoding");
                        auto result = Data::serializeDataToJson(*handle, outStream, options);
                        if (result.hasValue())
                        {
                            return CommandResult::makeSuccess(String("Wrote ") + StringUtilities::toString(static_cast<uint64>(result.getValue())) + " bytes");
                        }
                        return CommandResult::makeError(result.getError());
                    }

                    // Generic binary serialization: recursively write fields and vectors as raw bytes
                    {
                        auto outStream = FileStream::make(Path(filePath), FileMode::Truncate);
                        if (!outStream.isOpened())
                        {
                            return CommandResult::makeError(String("Cannot open for write: ") + filePath);
                        }
                        auto result = Data::serializeDataToBinary(*handle, outStream);
                        if (result.hasValue())
                        {
                            return CommandResult::makeSuccess(String("Wrote ") + StringUtilities::toString(static_cast<uint64>(result.getValue())) + " bytes");
                        }
                        return CommandResult::makeError(result.getError());
                    }
                });

        // data read <id> <file> [--json]
        data
            .subcommand("read", "Deserialize a file into an existing handle")
            .flag('j', "json", "Read from JSON instead of binary", false)
            .arg("id", "Handle id", true)
            .arg("file", "Input file path", true)
            .onInvoke(
                [&](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.getCount() < 2)
                    {
                        return CommandResult::makeError("Usage: data read <id> <file> [--json]");
                    }

                    auto& dataService = getService<Data::DataService>();
                    auto idOpt = StringUtilities::tryParseUInt64(context.positionals[0]);

                    if (!idOpt.hasValue())
                    {
                        return CommandResult::makeError("Invalid handle id");
                    }

                    uint64 id = *idOpt;

                    auto existing = dataService.getHandle(id);

                    if (!existing)
                    {
                        return CommandResult::makeError("Handle not found");
                    }

                    String path = context.positionals[1];
                    bool asJson = context.getFlag("json");

                    if (asJson)
                    {
                        auto inStream = FileStream::make(Path(path), FileMode::Read);
                        if (!inStream.isOpened())
                        {
                            return CommandResult::makeError(String("Cannot open: ") + path);
                        }

                        auto result = Data::deserializeDataFromJson(id, inStream);
                        if (result.hasValue())
                        {
                            return Console::CommandResult::makeSuccess("OK");
                        }

                        return CommandResult::makeError(result.getError());
                    }

                    // Generic binary deserialization via type info into existing payload
                    {
                        auto inStream = FileStream::make(Path(path), FileMode::Read);
                        if (!inStream.isOpened())
                        {
                            return CommandResult::makeError(String("Cannot open: ") + path);
                        }

                        auto result = Data::deserializeDataFromBinary(id, inStream);
                        if (result.hasValue())
                        {
                            return CommandResult::makeSuccess(String("Read ") + StringUtilities::toString(static_cast<uint64>(result.getValue())) + " bytes");
                        }

                        return CommandResult::makeError(result.getError());
                    }
                });

        registerArchiveCommands(data);
        registerImageCommands(data);
        registerTextCommands(data);
        registerHistoryCommands(data);
    }
}
