#include "Mosaic/Core/Commands/Commands.hpp"

#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/PropertyPath.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Data/Serializer.hpp"
#include "Mosaic/Services/ConsoleService.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"

namespace Mosaic
{
    using Console::CommandContext;
    using Console::CommandResult;
    using Console::ConsoleService;

    void registerTypeCommands(ConsoleService& console)
    {
        auto root = console.commandsRoot();
        auto type = root.subcommand("type", "Type information");

        type
            .subcommand("list", "List all registered types")
            .flag('q', "qualified", "Show fully qualified names", false)
            .onInvoke(
                [](CommandContext const& invocation) -> CommandResult
                {
                    bool showQualified = invocation.getFlag("qualified");

                    String filter;

                    if (!invocation.positionals.isEmpty())
                    {
                        filter = Mosaic::StringUtilities::toLower(invocation.positionals[0]);
                    }

                    auto& typeRegistry = TypeRegistry::get();
                    auto all = typeRegistry.getAllTypes();
                    std::sort(
                        all.begin(), all.end(), [&](auto a, auto b)
                        {
                            return (showQualified ? a->qualifiedName : a->name) < (showQualified ? b->qualifiedName : b->name);
                        });

                    StringBuilder out;
                    out.appendLine("Registered Types:");
                    bool any = false;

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

                        any = true;
                        out.append("  ");
                        out.append(displayName);
                        out.appendLine();
                    }

                    if (!any)
                    {
                        out.appendLine("  (none)");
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

                    Console::IndentScope scope;
                    Data::renderTypeToConsole(typeDescriptor, showQualified);
                    return CommandResult::makeSuccess();
                });

        type
            .subcommand("get", "Get info from a type descriptor via path")
            .arg("path", "Path like Type.Field or Type@Attribute", true)
            .onInvoke(
                [](CommandContext const& context) -> CommandResult
                {
                    if (context.positionals.isEmpty())
                    {
                        return CommandResult::makeError("Usage: type get <Type.Field|Type@Attribute>");
                    }

                    String const& pathStr = context.positionals[0];
                    PropertyPath path = parsePropertyPath(pathStr);

                    TypePathResult res;

                    if (!resolveTypePath(path, res))
                    {
                        return CommandResult::makeError("Path not found");
                    }

                    StringBuilder out;

                    if (res.hasAttribute)
                    {
                        out.append("Attribute ");
                        out.append(res.attributeName);
                        out.append(": ");
                        out.append(res.attributeValue);
                        return CommandResult::makeSuccess(out.takeString());
                    }

                    if (res.field)
                    {
                        out.append("Field ");
                        out.append(res.field->name);
                        out.append(" : ");
                        out.append(TypeRegistry::get().getTypeNameFromId(res.field->fieldTypeId));
                        return CommandResult::makeSuccess(out.takeString());
                    }

                    if (res.property)
                    {
                        out.append("Property ");
                        out.append(res.property->name);
                        out.append(" : ");
                        out.append(TypeRegistry::get().getTypeNameFromId(res.property->propertyTypeId));
                        if (res.property->isReadOnly)
                        {
                            out.append(" (read-only)");
                        }
                        return CommandResult::makeSuccess(out.takeString());
                    }

                    return CommandResult::makeError("Unsupported path");
                });
    }
}
