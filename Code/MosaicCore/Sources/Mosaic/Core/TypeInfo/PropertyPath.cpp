#include "Mosaic/Core/TypeInfo/PropertyPath.hpp"
#include "Mosaic/Core/StringUtilities.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"

namespace Mosaic
{
    static Optional<usize> parseIndex(String const& token)
    {
        auto lb = token.findFirstOf('[');
        if (lb == String::InvalidIndex)
            return nilOption;
        auto rb = token.findFirstOf(']', lb + 1);
        if (rb == String::InvalidIndex || rb <= lb + 1)
            return nilOption;
        String num = token.substring(lb + 1, rb - lb - 1);
        auto v = StringUtilities::tryParseUInt64(num);
        if (v.hasValue())
        {
            return static_cast<usize>(*v);
        }
        return nilOption;
    }

    PropertyPath parsePropertyPath(String const& input)
    {
        PropertyPath path;
        String trimmed = StringUtilities::trim(input);

        // Split root and rest on first '.' or '@'
        usize atPos = trimmed.findFirstOf('@');
        usize dotPos = trimmed.findFirstOf('.');
        if (atPos != String::InvalidIndex && (dotPos == String::InvalidIndex || atPos < dotPos))
        {
            path.rootTypeName = trimmed.substring(0, atPos);
            PropertyPathSegment seg;
            seg.kind = PropertyPathSegment::Kind::Attribute;
            seg.name = trimmed.substring(atPos + 1);
            path.segments.append(seg);
            return path;
        }

        if (dotPos != String::InvalidIndex)
        {
            path.rootTypeName = trimmed.substring(0, dotPos);
            String remainder = trimmed.substring(dotPos + 1);
            // Tokenize by '.'
            String token;

            for (char c : remainder)
            {
                if (c == '.')
                {
                    if (!token.isEmpty())
                    {
                        PropertyPathSegment seg;
                        seg.kind = PropertyPathSegment::Kind::Field;
                        seg.name = token;
                        auto idx = parseIndex(token);
                        if (idx.hasValue())
                        {
                            seg.index = idx;
                            seg.name = token.substring(0, token.findFirstOf('['));
                        }
                        path.segments.append(std::move(seg));
                        token.removeAll();
                    }
                }
                else
                {
                    token += c;
                }
            }

            if (!token.isEmpty())
            {
                PropertyPathSegment seg;
                seg.kind = PropertyPathSegment::Kind::Field;
                seg.name = token;
                auto idx = parseIndex(token);
                if (idx.hasValue())
                {
                    seg.index = idx;
                    seg.name = token.substring(0, token.findFirstOf('['));
                }
                path.segments.append(std::move(seg));
            }

            return path;
        }

        // No separators: either root type or instance-relative single segment
        if (!trimmed.isEmpty())
        {
            // By default treat as single segment (for instance uses)
            PropertyPathSegment seg;
            seg.kind = PropertyPathSegment::Kind::Field;
            seg.name = trimmed;
            auto idx = parseIndex(trimmed);
            if (idx.hasValue())
            {
                seg.index = idx;
                seg.name = trimmed.substring(0, trimmed.findFirstOf('['));
            }
            path.segments.append(std::move(seg));
        }
        return path;
    }

    bool resolveTypePath(PropertyPath const& path, TypePathResult& out)
    {
        out = {};
        if (path.rootTypeName.isEmpty())
            return false;
        TypeDescriptor const* td = TypeRegistry::get().findType(path.rootTypeName);
        if (!td)
        {
            // Try unqualified lookup (unique match)
            Vector<TypeDescriptor const*> matches;
            auto all = TypeRegistry::get().getAllTypes();

            for (auto const t : all)
            {
                if (t->name == path.rootTypeName || StringUtilities::equalsIgnoreCase(t->name, path.rootTypeName))
                {
                    matches.append(t);
                }
            }

            if (matches.getCount() == 1)
            {
                td = matches[0];
            }
            else
            {
                return false;
            }
        }

        if (!td)
            return false;
        if (path.segments.isEmpty())
            return false;
        PropertyPathSegment const& seg = path.segments[0];
        if (seg.kind == PropertyPathSegment::Kind::Attribute)
        {
            out.type = td;
            auto it = td->attributes.find(seg.name);
            if (it != td->attributes.end())
            {
                out.hasAttribute = true;
                out.attributeName = seg.name;
                out.attributeValue = it->second.getValueAsString();
                return true;
            }

            return false;
        }
        // Field (exact)
        if (auto* f = td->findField(seg.name))
        {
            out.type = td;
            out.field = f;
            return true;
        }
        // Field (case-insensitive fallback)
        for (auto const& f : td->fields)
        {
            if (StringUtilities::equalsIgnoreCase(f.name, seg.name))
            {
                out.type = td;
                out.field = &f;
                return true;
            }
        }
        // Property (exact)
        if (auto* p = td->findProperty(seg.name))
        {
            out.type = td;
            out.property = p;
            return true;
        }
        // Property (case-insensitive fallback)
        for (auto const& p : td->properties)
        {
            if (StringUtilities::equalsIgnoreCase(p.name, seg.name))
            {
                out.type = td;
                out.property = &p;
                return true;
            }
        }
        return false;
    }

    bool resolveInstancePath(TypeDescriptor const* rootType,
                             void const* rootInstance,
                             PropertyPath const& path,
                             InstancePathResult& out)
    {
        out = {};
        TypeDescriptor const* currentType = rootType;
        void const* currentPtr = rootInstance;
        if (!currentType || !currentPtr)
            return false;
        if (path.segments.isEmpty())
        {
            out.valueType = currentType;
            out.valuePtr = currentPtr;
            return true;
        }
        for (auto const& seg : path.segments)
        {
            if (seg.kind == PropertyPathSegment::Kind::Field)
            {
                auto* field = currentType->findField(seg.name);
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
                    // Fallback: property with same name
                    auto* prop = currentType->findProperty(seg.name);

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
                        return false;
                    currentPtr = prop->getter(currentPtr);
                    currentType = TypeRegistry::get().findType(prop->propertyTypeId);
                }
            }
            else if (seg.kind == PropertyPathSegment::Kind::Property)
            {
                auto* prop = currentType->findProperty(seg.name);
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
                    return false;
                currentPtr = prop->getter(currentPtr);
                currentType = TypeRegistry::get().findType(prop->propertyTypeId);
            }
            else
            {
                // Attribute segment is not applicable for instances
                return false;
            }

            if (seg.index.hasValue())
            {
                if (!currentType || !currentType->isVector())
                    return false;
                usize idx = *seg.index;
                void const* elem = currentType->getVectorElementPointer(currentPtr, idx);
                if (!elem)
                    return false;
                TypeId elemTypeId = currentType->vectorElementTypeId;
                currentType = TypeRegistry::get().findType(elemTypeId);
                currentPtr = elem;
            }
        }
        out.valueType = currentType;
        out.valuePtr = currentPtr;
        return true;
    }
}
