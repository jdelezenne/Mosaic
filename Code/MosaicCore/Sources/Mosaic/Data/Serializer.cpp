#include "Mosaic/Data/Serializer.hpp"

#include "Ark/Collections/Array.hpp"
#include "Ark/Strings/Base64.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include "Mosaic/Core/TypeInfo/TypeRegistry.hpp"
#include "Mosaic/Data/DataHandle.hpp"
#include "Mosaic/Data/DataService.hpp"
#include "Mosaic/Services/ConsoleWriter.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/Stream.hpp"
#include "Mosaic/Storage/StreamReader.hpp"
#include "Mosaic/Storage/StreamWriter.hpp"

#include <nlohmann/json.hpp>

namespace Mosaic::Data
{

    auto writeEnumValue(TypeDescriptor const* typeDescriptor, void const* ptr)
    {
        int64 value = 0;
        switch (typeDescriptor->size)
        {
            case 1:
                value = static_cast<int64>(static_cast<unsigned char>(*static_cast<int8 const*>(ptr)));
                break;
            case 2:
                value = static_cast<int64>(*static_cast<int16 const*>(ptr));
                break;
            case 4:
                value = static_cast<int64>(*static_cast<int32 const*>(ptr));
                break;
            case 8:
                value = static_cast<int64>(*static_cast<int64 const*>(ptr));
                break;
            default:
                value = 0;
                break;
        }

        String name = TypeRegistry::get().enumValueToString(typeDescriptor->typeId, value);
        if (name.isEmpty())
        {
            Console::write("{}", value);
        }
        else
        {
            Console::write(name);
        }
    };

    auto writeValue(TypeDescriptor const* typeDescriptor, void const* ptr)
    {
        if (typeDescriptor == nullptr || ptr == nullptr)
        {
            Console::write("<null>");
            return;
        }

        if (typeDescriptor->isEnum())
        {
            writeEnumValue(typeDescriptor, ptr);
            return;
        }

        if (typeDescriptor->isVector())
        {
            usize count = typeDescriptor->getVectorSize(ptr);

            Console::write("[count={}]", static_cast<uint64>(count));
            return;
        }

        if (typeDescriptor->isClass())
        {
            Console::write(typeDescriptor->name);
            return;
        }

        // Render booleans as true/false
        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(bool))
        {
            bool v = *static_cast<bool const*>(ptr);
            Console::write(v ? "true" : "false");
            return;
        }

        // Render String content
        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(String))
        {
            Console::write(*static_cast<String const*>(ptr));
            return;
        }

        // Render floating points
        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(float))
        {
            Console::write("{}", *static_cast<float const*>(ptr));
            return;
        }
        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(double))
        {
            Console::write("{}", *static_cast<double const*>(ptr));
            return;
        }

        // Fallback by size as integer
        switch (typeDescriptor->size)
        {
            case 1:
                Console::write("{}", *static_cast<int8 const*>(ptr));
                break;
            case 2:
                Console::write("{}", *static_cast<int16 const*>(ptr));
                break;
            case 4:
                Console::write("{}", *static_cast<int32 const*>(ptr));
                break;
            case 8:
                Console::write("{}", *static_cast<int64 const*>(ptr));
                break;
            default:
                Console::write("<unknown>");
                break;
        }
    };

    static void appendJsonEscaped(StringBuilder& out, String const& s)
    {
        for (usize i = 0; i < s.getCount(); ++i)
        {
            char c = s[i];
            switch (c)
            {
                case '\\':
                    out.append("\\\\");
                    break;
                case '"':
                    out.append("\\\"");
                    break;
                case '\b':
                    out.append("\\b");
                    break;
                case '\f':
                    out.append("\\f");
                    break;
                case '\n':
                    out.append("\\n");
                    break;
                case '\r':
                    out.append("\\r");
                    break;
                case '\t':
                    out.append("\\t");
                    break;
                default:
                {
                    unsigned char uc = static_cast<unsigned char>(c);

                    if (uc < 0x20)
                    {
                        out.appendFormat("\\u%04X", static_cast<unsigned>(uc));
                    }
                    else
                    {
                        out.append(c);
                    }
                }
                break;
            }
        }
    }

    static void writeJsonValue(
        TypeDescriptor const* typeDescriptor,
        void const* ptr,
        StringBuilder& out,
        int depth,
        JsonWriteOptions const& options = {});

    static void writeJsonObject(TypeDescriptor const* typeDescriptor, void const* instance, StringBuilder& out, int depth, JsonWriteOptions const& options = {})
    {
        out.append("{");
        bool first = true;
        // Fields
        for (auto const& field : typeDescriptor->fields)
        {
            if (!first)
            {
                out.append(",");
            }
            first = false;
            out.append("\"");
            out.append(field.name);
            out.append("\":");
            auto fieldType = TypeRegistry::get().findType(field.fieldTypeId);
            void const* fieldValue = field.getRawPtr(instance);
            writeJsonValue(fieldType, fieldValue, out, depth + 1, options);
        }
        // Properties
        for (auto const& property : typeDescriptor->properties)
        {
            if (!first)
            {
                out.append(",");
            }
            first = false;
            out.append("\"");
            out.append(property.name);
            out.append("\":");
            auto propertyType = TypeRegistry::get().findType(property.propertyTypeId);
            void const* propertyValue = property.getter ? property.getter(instance) : nullptr;
            writeJsonValue(propertyType, propertyValue, out, depth + 1, options);
        }
        out.append("}");
    }

    static void writeBase64FromVectorUint8(TypeDescriptor const* vectorType, void const* vecPtr, StringBuilder& out)
    {
        Vector<uint8> bytes;
        usize count = vectorType->getVectorSize(vecPtr);
        bytes.reserve(count);
        for (usize i = 0; i < count; ++i)
        {
            void const* elem = vectorType->getVectorElementPointer(vecPtr, i);
            uint8 v = (elem != nullptr) ? *static_cast<uint8 const*>(elem) : 0;
            bytes.append(v);
        }
        Ark::String const encoded = Ark::Base64::encode(bytes.asPointer(), bytes.getCount());
        out.append(String(encoded.asPointer(), encoded.getCount()));
    }

    static void writeJsonVector(TypeDescriptor const* vectorType, void const* vecPtr, StringBuilder& out, int depth, JsonWriteOptions const& options)
    {
        if (vectorType->vectorElementTypeId == MOSAIC_TYPE_ID(uint8))
        {
            if (options.useBase64)
            {
                out.append("\"");
                writeBase64FromVectorUint8(vectorType, vecPtr, out);
                out.append("\"");
                return;
            }
        }
        out.append("[");
        usize count = vectorType->getVectorSize(vecPtr);
        auto* elemType = TypeRegistry::get().findType(vectorType->vectorElementTypeId);
        for (usize i = 0; i < count; ++i)
        {
            if (i > 0)
            {
                out.append(",");
            }
            void const* elemPtr = vectorType->getVectorElementPointer(vecPtr, i);
            writeJsonValue(elemType, elemPtr, out, depth + 1, options);
        }
        out.append("]");
    }

    static void writeJsonValue(TypeDescriptor const* typeDescriptor, void const* ptr, StringBuilder& out, int depth, JsonWriteOptions const& options)
    {
        if (ptr == nullptr || typeDescriptor == nullptr)
        {
            out.append("null");
            return;
        }

        if (typeDescriptor->isEnum())
        {
            int64 value = 0;
            switch (typeDescriptor->size)
            {
                case 1:
                    value = static_cast<int64>(static_cast<unsigned char>(*static_cast<int8 const*>(ptr)));
                    break;
                case 2:
                    value = static_cast<int64>(*static_cast<int16 const*>(ptr));
                    break;
                case 4:
                    value = static_cast<int64>(*static_cast<int32 const*>(ptr));
                    break;
                case 8:
                    value = static_cast<int64>(*static_cast<int64 const*>(ptr));
                    break;
                default:
                    value = 0;
                    break;
            }

            String name = TypeRegistry::get().enumValueToString(typeDescriptor->typeId, value);
            if (name.isEmpty())
            {
                out.appendFormat("{}", value);
            }
            else
            {
                out.append("\"");
                appendJsonEscaped(out, name);
                out.append("\"");
            }

            return;
        }

        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(bool))
        {
            bool v = *static_cast<bool const*>(ptr);
            out.append(v ? "true" : "false");
            return;
        }

        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(String))
        {
            String const& s = *static_cast<String const*>(ptr);
            out.append("\"");
            appendJsonEscaped(out, s);
            out.append("\"");
            return;
        }

        if (typeDescriptor->isVector())
        {
            writeJsonVector(typeDescriptor, ptr, out, depth + 1, options);
            return;
        }

        if (typeDescriptor->isClass())
        {
            writeJsonObject(typeDescriptor, ptr, out, depth + 1, options);
            return;
        }

        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(float))
        {
            out.appendFormat("{}", *static_cast<float const*>(ptr));
            return;
        }

        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(double))
        {
            out.appendFormat("{}", *static_cast<double const*>(ptr));
            return;
        }

        switch (typeDescriptor->size)
        {
            case 1:
                out.appendFormat("{}", static_cast<long long>(*static_cast<int8 const*>(ptr)));
                break;
            case 2:
                out.appendFormat("{}", static_cast<long long>(*static_cast<int16 const*>(ptr)));
                break;
            case 4:
                out.appendFormat("{}", static_cast<long long>(*static_cast<int32 const*>(ptr)));
                break;
            case 8:
                out.appendFormat("{}", static_cast<long long>(*static_cast<int64 const*>(ptr)));
                break;
            default:
                out.append("null");
                break;
        }
    }

    static uint64 writeBinary(TypeDescriptor const* typeDescriptor, void const* ptr, StreamWriter& writer)
    {
        if (typeDescriptor == nullptr || ptr == nullptr)
        {
            return 0;
        }

        if (typeDescriptor->isVector())
        {
            uint64 total = 0;
            auto* elemType = TypeRegistry::get().findType(typeDescriptor->vectorElementTypeId);
            usize count = typeDescriptor->getVectorSize(ptr);

            for (usize i = 0; i < count; ++i)
            {
                void const* elemPtr = typeDescriptor->getVectorElementPointer(ptr, i);
                total += writeBinary(elemType, elemPtr, writer);
            }

            return total;
        }

        if (typeDescriptor->isClass())
        {
            uint64 total = 0;

            for (auto const& field : typeDescriptor->fields)
            {
                auto* fieldType = TypeRegistry::get().findType(field.fieldTypeId);
                void const* fieldPtr = field.getRawPtr(ptr);
                total += writeBinary(fieldType, fieldPtr, writer);
            }

            return total;
        }

        uint64 size = static_cast<uint64>(typeDescriptor->size);
        writer.writeBytes(ptr, static_cast<usize>(size));
        return size;
    }

    static uint64 readBinary(TypeDescriptor const* typeDescriptor, void* ptr, StreamReader& reader)
    {
        if (typeDescriptor == nullptr || ptr == nullptr)
        {
            return 0;
        }

        if (typeDescriptor->isVector())
        {
            // For generic reading, we expect the stream to contain a contiguous sequence sized to existing vector length
            uint64 total = 0;
            usize count = typeDescriptor->getVectorSize(ptr);
            auto* elemType = TypeRegistry::get().findType(typeDescriptor->vectorElementTypeId);

            for (usize i = 0; i < count; ++i)
            {
                void* elemPtr = typeDescriptor->getVectorElementPointer(ptr, i);
                total += readBinary(elemType, elemPtr, reader);
            }

            return total;
        }

        if (typeDescriptor->isClass())
        {
            uint64 total = 0;

            for (auto const& field : typeDescriptor->fields)
            {
                auto* fieldType = TypeRegistry::get().findType(field.fieldTypeId);
                void* fieldPtr = field.getRawPtr(ptr);
                total += readBinary(fieldType, fieldPtr, reader);
            }

            return total;
        }

        uint64 size = static_cast<uint64>(typeDescriptor->size);
        reader.readBytes(ptr, static_cast<usize>(size));
        return size;
    }

    static bool readJsonValue(TypeDescriptor const* typeDescriptor, void* ptr, nlohmann::json const& j);

    static bool readJsonObject(TypeDescriptor const* typeDescriptor, void* instance, nlohmann::json const& j)
    {
        if (!j.is_object())
        {
            return false;
        }
        for (auto const& field : typeDescriptor->fields)
        {
            auto it = j.find(field.name.stdString());
            if (it == j.end())
            {
                continue;
            }
            auto* fieldType = TypeRegistry::get().findType(field.fieldTypeId);
            void* fieldPtr = field.getRawPtr(instance);
            if (!readJsonValue(fieldType, fieldPtr, *it))
            {
                return false;
            }
        }
        return true;
    }

    static bool readJsonVector(TypeDescriptor const* vectorType, void* vecPtr, nlohmann::json const& json)
    {
        auto* elemType = TypeRegistry::get().findType(vectorType->vectorElementTypeId);
        usize count = vectorType->getVectorSize(vecPtr);

        // Special case: Vector<uint8> may be provided as Base64 string
        if (vectorType->vectorElementTypeId == MOSAIC_TYPE_ID(uint8) && json.is_string())
        {
            String b64 = String(json.get<std::string>());
            Ark::Collections::Array<uint8> decoded;
            if (!Ark::Base64::decode(b64.asPointer(), b64.getCount(), decoded))
            {
                return false;
            }

            if (decoded.getCount() != count)
            {
                return false; // cannot resize generically; lengths must match
            }
            for (usize i = 0; i < count; ++i)
            {
                void* elemPtr = vectorType->getVectorElementPointer(vecPtr, i);
                if (elemPtr != nullptr)
                {
                    *static_cast<uint8*>(elemPtr) = decoded[i];
                }
            }

            return true;
        }

        if (!json.is_array())
        {
            return false;
        }

        if (json.size() != count)
        {
            return false;
        }
        for (usize i = 0; i < count; ++i)
        {
            void* elemPtr = vectorType->getVectorElementPointer(vecPtr, i);
            if (!readJsonValue(elemType, elemPtr, json[static_cast<size_t>(i)]))
            {
                return false;
            }
        }
        return true;
    }

    static bool readJsonValue(TypeDescriptor const* typeDescriptor, void* ptr, nlohmann::json const& json)
    {
        if (typeDescriptor == nullptr || ptr == nullptr)
        {
            return false;
        }

        if (typeDescriptor->isEnum())
        {
            if (json.is_string())
            {
                String name = String(json.get<std::string>());
                auto* ev = typeDescriptor->findEnumValue(name);
                if (ev == nullptr)
                {
                    return false;
                }

                switch (typeDescriptor->size)
                {
                    case 1:
                        *static_cast<int8_t*>(ptr) = static_cast<int8_t>(ev->value);
                        break;
                    case 2:
                        *static_cast<int16_t*>(ptr) = static_cast<int16_t>(ev->value);
                        break;
                    case 4:
                        *static_cast<int32_t*>(ptr) = static_cast<int32_t>(ev->value);
                        break;
                    case 8:
                        *static_cast<int64_t*>(ptr) = static_cast<int64_t>(ev->value);
                        break;
                    default:
                        return false;
                }
                return true;
            }

            if (json.is_number_integer())
            {
                int64_t v = json.get<int64_t>();
                switch (typeDescriptor->size)
                {
                    case 1:
                        *static_cast<int8_t*>(ptr) = static_cast<int8_t>(v);
                        break;
                    case 2:
                        *static_cast<int16_t*>(ptr) = static_cast<int16_t>(v);
                        break;
                    case 4:
                        *static_cast<int32_t*>(ptr) = static_cast<int32_t>(v);
                        break;
                    case 8:
                        *static_cast<int64_t*>(ptr) = static_cast<int64_t>(v);
                        break;
                    default:
                        return false;
                }
                return true;
            }

            return false;
        }

        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(bool))
        {
            if (!json.is_boolean())
            {
                return false;
            }
            *static_cast<bool*>(ptr) = json.get<bool>();
            return true;
        }

        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(String))
        {
            if (!json.is_string())
            {
                return false;
            }
            *static_cast<String*>(ptr) = String(json.get<std::string>());
            return true;
        }

        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(float))
        {
            if (!json.is_number())
            {
                return false;
            }
            *static_cast<float*>(ptr) = static_cast<float>(json.get<double>());
            return true;
        }

        if (typeDescriptor->typeId == MOSAIC_TYPE_ID(double))
        {
            if (!json.is_number())
            {
                return false;
            }
            *static_cast<double*>(ptr) = json.get<double>();
            return true;
        }

        if (typeDescriptor->isVector())
        {
            return readJsonVector(typeDescriptor, ptr, json);
        }

        if (typeDescriptor->isClass())
        {
            return readJsonObject(typeDescriptor, ptr, json);
        }

        if (json.is_number_integer())
        {
            int64_t v = json.get<int64_t>();
            switch (typeDescriptor->size)
            {
                case 1:
                    *static_cast<int8_t*>(ptr) = static_cast<int8_t>(v);
                    break;
                case 2:
                    *static_cast<int16_t*>(ptr) = static_cast<int16_t>(v);
                    break;
                case 4:
                    *static_cast<int32_t*>(ptr) = static_cast<int32_t>(v);
                    break;
                case 8:
                    *static_cast<int64_t*>(ptr) = static_cast<int64_t>(v);
                    break;
                default:
                    return false;
            }

            return true;
        }

        if (json.is_number_unsigned())
        {
            uint64_t v = json.get<uint64_t>();
            switch (typeDescriptor->size)
            {
                case 1:
                    *static_cast<uint8_t*>(ptr) = static_cast<uint8_t>(v);
                    break;
                case 2:
                    *static_cast<uint16_t*>(ptr) = static_cast<uint16_t>(v);
                    break;
                case 4:
                    *static_cast<uint32_t*>(ptr) = static_cast<uint32_t>(v);
                    break;
                case 8:
                    *static_cast<uint64_t*>(ptr) = static_cast<uint64_t>(v);
                    break;
                default:
                    return false;
            }

            return true;
        }

        if (json.is_number_float())
        {
            double v = json.get<double>();
            if (typeDescriptor->size == sizeof(float))
            {
                *static_cast<float*>(ptr) = static_cast<float>(v);
                return true;
            }

            if (typeDescriptor->size == sizeof(double))
            {
                *static_cast<double*>(ptr) = v;
                return true;
            }
        }
        return false;
    }

    auto writeObject(TypeDescriptor const* typeDescriptor, void const* instance, int depth)
    {
        if (typeDescriptor == nullptr || instance == nullptr)
        {
            return;
        }

        if (!typeDescriptor->fields.isEmpty())
        {
            Console::writeLine("Fields:");

            Console::IndentScope s;

            for (auto const& field : typeDescriptor->fields)
            {
                auto fieldTypeDesc = TypeRegistry::get().findType(field.fieldTypeId);

                void const* fieldValue = field.getRawPtr(instance);
                if (fieldTypeDesc != nullptr)
                {
                    bool isOptional = fieldTypeDesc->name.contains("Optional<") || fieldTypeDesc->qualifiedName.contains("Mosaic::Optional<") || fieldTypeDesc->qualifiedName.contains("std::optional<");

                    if (fieldTypeDesc->isVector() && isOptional)
                    {
                        usize count = fieldTypeDesc->getVectorSize(fieldValue);
                        if (count == 0)
                        {
                            // Skip printing empty optionals entirely
                            continue;
                        }

                        Console::write(field.name);
                        Console::write(": ");

                        auto* elemType = TypeRegistry::get().findType(fieldTypeDesc->vectorElementTypeId);
                        void const* elemPtr = fieldTypeDesc->getVectorElementPointer(fieldValue, 0);
                        if (elemType != nullptr)
                        {
                            if (elemType->isClass())
                            {
                                Console::write(elemType->name);
                                Console::writeLine();
                                Console::IndentScope sss;
                                writeObject(elemType, elemPtr, depth + 2);
                            }
                            else
                            {
                                writeValue(elemType, elemPtr);
                                Console::writeLine();
                            }
                        }

                        continue;
                    }

                    else if (fieldTypeDesc->isVector())
                    {
                        Console::write(field.name);
                        Console::write(": ");
                        usize count = fieldTypeDesc->getVectorSize(fieldValue);
                        auto* elemType = TypeRegistry::get().findType(fieldTypeDesc->vectorElementTypeId);

                        if (elemType != nullptr && fieldTypeDesc->vectorElementTypeId == MOSAIC_TYPE_ID(uint8))
                        {
                            if (count == 0)
                            {
                                Console::write("[count=0]");
                                Console::writeLine();
                            }
                            else
                            {
                                String b64 = encodeVectorUint8ToBase64(fieldTypeDesc, fieldValue);
                                Console::write("[count={}] base64='", static_cast<uint64>(count));
                                Console::write(b64);
                                Console::write("'");
                                Console::writeLine();
                            }
                        }
                        else
                        {
                            Console::write("[count={}]", static_cast<uint64>(count));
                            Console::writeLine();
                            if (elemType != nullptr)
                            {
                                Console::IndentScope ss;
                                for (usize i = 0; i < count; ++i)
                                {
                                    Console::write("[{}] ", static_cast<uint64>(i));
                                    void const* elemPtr = fieldTypeDesc->getVectorElementPointer(fieldValue, i);
                                    if (elemType->isClass())
                                    {
                                        Console::write(elemType->name);
                                        Console::writeLine();
                                        Console::IndentScope sss;
                                        writeObject(elemType, elemPtr, depth + 2);
                                    }
                                    else
                                    {
                                        writeValue(elemType, elemPtr);
                                        Console::writeLine();
                                    }
                                }
                            }
                        }
                    }
                    else if (fieldTypeDesc->isClass())
                    {
                        Console::write(field.name);
                        Console::write(": ");
                        Console::write(fieldTypeDesc->name);
                        Console::writeLine();
                        Console::IndentScope ss;
                        writeObject(fieldTypeDesc, fieldValue, depth + 1);
                    }
                    else
                    {
                        Console::write(field.name);
                        Console::write(": ");
                        writeValue(fieldTypeDesc, fieldValue);
                        Console::writeLine();
                    }
                }
            }
        }

        if (!typeDescriptor->properties.isEmpty())
        {
            Console::writeLine("Properties:");

            Console::IndentScope s;

            for (auto const& property : typeDescriptor->properties)
            {
                auto propertyTypeDesc = TypeRegistry::get().findType(property.propertyTypeId);

                void const* propertyValue = property.getter ? property.getter(instance) : nullptr;
                if (propertyTypeDesc != nullptr)
                {
                    bool isOptional = propertyTypeDesc->name.contains("Optional<") || propertyTypeDesc->qualifiedName.contains("Mosaic::Optional<") || propertyTypeDesc->qualifiedName.contains("std::optional<");

                    if (propertyTypeDesc->isVector() && isOptional)
                    {
                        usize count = propertyTypeDesc->getVectorSize(propertyValue);
                        if (count == 0)
                        {
                            // Skip printing empty optionals entirely
                            continue;
                        }

                        Console::write(property.name);
                        Console::write(": ");

                        auto* elemType = TypeRegistry::get().findType(propertyTypeDesc->vectorElementTypeId);
                        void const* elemPtr = propertyTypeDesc->getVectorElementPointer(propertyValue, 0);
                        if (elemType != nullptr)
                        {
                            if (elemType->isClass())
                            {
                                Console::write(propertyTypeDesc->name);
                                Console::writeLine();
                                Console::IndentScope sss;
                                writeObject(elemType, elemPtr, depth + 2);
                            }
                            else
                            {
                                writeValue(elemType, elemPtr);
                                Console::writeLine();
                            }
                        }

                        continue;
                    }

                    else if (propertyTypeDesc->isVector())
                    {
                        Console::write(property.name);
                        Console::write(": ");
                        usize count = propertyTypeDesc->getVectorSize(propertyValue);
                        auto* elemType = TypeRegistry::get().findType(propertyTypeDesc->vectorElementTypeId);
                        if (elemType != nullptr && propertyTypeDesc->vectorElementTypeId == MOSAIC_TYPE_ID(uint8))
                        {
                            if (count == 0)
                            {
                                Console::write("[count=0]");
                                Console::writeLine();
                            }
                            else
                            {
                                String b64 = encodeVectorUint8ToBase64(propertyTypeDesc, propertyValue);
                                Console::write("[count={}] base64='", static_cast<uint64>(count));
                                Console::write(b64);
                                Console::write("'");
                                Console::writeLine();
                            }
                        }
                        else
                        {
                            Console::write("[count={}]", static_cast<uint64>(count));
                            Console::writeLine();
                            if (elemType != nullptr)
                            {
                                Console::IndentScope ss;
                                for (usize i = 0; i < count; ++i)
                                {
                                    Console::write("[{}] ", static_cast<uint64>(i));
                                    void const* elemPtr = propertyTypeDesc->getVectorElementPointer(propertyValue, i);
                                    if (elemType->isClass())
                                    {
                                        Console::write(elemType->name);
                                        Console::writeLine();
                                        Console::IndentScope sss;
                                        writeObject(elemType, elemPtr, depth + 2);
                                    }
                                    else
                                    {
                                        writeValue(elemType, elemPtr);
                                        Console::writeLine();
                                    }
                                }
                            }
                        }
                    }
                    else if (propertyTypeDesc->isClass())
                    {
                        Console::write(property.name);
                        Console::write(": ");
                        Console::write(propertyTypeDesc->name);
                        Console::writeLine();
                        Console::IndentScope ss;
                        writeObject(propertyTypeDesc, propertyValue, depth + 1);
                    }
                    else
                    {
                        Console::write(property.name);
                        Console::write(": ");
                        writeValue(propertyTypeDesc, propertyValue);
                        Console::writeLine();
                    }
                }
            }
        }
    };

    Result<usize, String> serializeDataToBinary(DataHandle handle, Stream& stream)
    {
        auto* typeDescriptor = TypeRegistry::get().findType(handle.getType().typeId);

        if (typeDescriptor == nullptr)
        {
            return makeError("Type not found");
        }

        StreamWriter writer(stream);
        uint64 total = writeBinary(typeDescriptor, handle.getDecoder()->getData(), writer);
        return total;
    }

    Result<usize, String> serializeDataToJson(DataHandle handle, Stream& stream, JsonWriteOptions const& options)
    {
        auto* typeDescriptor = TypeRegistry::get().findType(handle.getType().typeId);

        if (typeDescriptor == nullptr)
        {
            return makeError("Type not found");
        }

        StringBuilder out;
        writeJsonObject(typeDescriptor, handle.getDecoder()->getData(), out, 0, options);

        String json = out.takeString();
        StreamWriter writer(stream);
        usize bytesWritten = writer.write(json) ? static_cast<usize>(json.getCount()) : 0;

        return bytesWritten;
    }

    Result<String, String> serializeDataToJsonString(DataHandle handle, JsonWriteOptions const& options)
    {
        auto* typeDescriptor = TypeRegistry::get().findType(handle.getType().typeId);
        if (typeDescriptor == nullptr)
        {
            return makeError<String>("Type not found");
        }
        StringBuilder out;
        writeJsonObject(typeDescriptor, handle.getDecoder()->getData(), out, 0, options);
        return out.takeString();
    }

    Result<String, String> serializeValueToJsonString(TypeDescriptor const* typeDescriptor, void const* ptr, JsonWriteOptions const& options)
    {
        if (typeDescriptor == nullptr)
        {
            return makeError<String>("Type not found");
        }
        StringBuilder out;
        writeJsonValue(typeDescriptor, ptr, out, 0, options);
        return out.takeString();
    }

    auto writeObjectCompact(TypeDescriptor const* typeDescriptor, void const* instance, ConsoleWriteOptions const& options)
    {
        if (typeDescriptor == nullptr || instance == nullptr)
        {
            return;
        }

        std::function<void(String const&, TypeDescriptor const*, void const*)> renderField;

        renderField = [&](String const& name, TypeDescriptor const* fieldTypeDesc, void const* value)
        {
            if (fieldTypeDesc == nullptr || value == nullptr)
            {
                return;
            }

            bool isOptional = fieldTypeDesc->name.contains("Optional<") ||
                              fieldTypeDesc->qualifiedName.contains("Mosaic::Optional<") ||
                              fieldTypeDesc->qualifiedName.contains("std::optional<");

            if (isOptional && fieldTypeDesc->isVector() && fieldTypeDesc->getVectorSize(value) == 0)
            {
                return;
            }

            Console::write(name);

            if (options.showTypes)
            {
                Console::write(": ");
                if (isOptional && fieldTypeDesc->isVector())
                {
                    auto* elemType = TypeRegistry::get().findType(fieldTypeDesc->vectorElementTypeId);
                    if (elemType != nullptr)
                    {
                        Console::write(elemType->name);
                        Console::write("?");
                    }
                    else
                    {
                        Console::write(fieldTypeDesc->name);
                    }
                }
                else
                {
                    Console::write(fieldTypeDesc->name);
                }
            }

            if (fieldTypeDesc->isVector())
            {
                usize count = fieldTypeDesc->getVectorSize(value);
                auto* elemType = TypeRegistry::get().findType(fieldTypeDesc->vectorElementTypeId);

                if (elemType != nullptr && fieldTypeDesc->vectorElementTypeId == MOSAIC_TYPE_ID(uint8))
                {
                    if (count == 0)
                    {
                        Console::writeLine(" [count=0]");
                    }
                    else
                    {
                        String b64 = encodeVectorUint8ToBase64(fieldTypeDesc, value);
                        Console::writeLine(" = [count={}] base64='{}'", static_cast<uint64>(count), b64);
                    }
                }
                else
                {
                    Console::writeLine(" [count={}]", static_cast<uint64>(count));
                    if (elemType != nullptr && elemType->isClass())
                    {
                        Console::IndentScope scope;
                        for (usize i = 0; i < count; ++i)
                        {
                            void const* elemPtr = fieldTypeDesc->getVectorElementPointer(value, i);
                            Console::writeLine("[{}]", static_cast<uint64>(i));
                            Console::IndentScope elemScope;

                            for (auto const& field : elemType->fields)
                            {
                                auto elemFieldTypeDesc = TypeRegistry::get().findType(field.fieldTypeId);
                                void const* elemFieldValue = field.getRawPtr(elemPtr);
                                renderField(field.name, elemFieldTypeDesc, elemFieldValue);
                            }

                            for (auto const& property : elemType->properties)
                            {
                                auto elemPropTypeDesc = TypeRegistry::get().findType(property.propertyTypeId);
                                void const* elemPropValue = property.getter ? property.getter(elemPtr) : nullptr;
                                renderField(property.name, elemPropTypeDesc, elemPropValue);
                            }
                        }
                    }
                }
            }
            else if (fieldTypeDesc->isClass())
            {
                Console::writeLine();
                Console::IndentScope scope;

                for (auto const& field : fieldTypeDesc->fields)
                {
                    auto nestedFieldTypeDesc = TypeRegistry::get().findType(field.fieldTypeId);
                    void const* nestedFieldValue = field.getRawPtr(value);
                    renderField(field.name, nestedFieldTypeDesc, nestedFieldValue);
                }

                for (auto const& property : fieldTypeDesc->properties)
                {
                    auto nestedPropTypeDesc = TypeRegistry::get().findType(property.propertyTypeId);
                    void const* nestedPropValue = property.getter ? property.getter(value) : nullptr;
                    renderField(property.name, nestedPropTypeDesc, nestedPropValue);
                }
            }
            else
            {
                Console::write(" = ");
                renderValueToConsole(fieldTypeDesc, value);
                Console::writeLine();
            }
        };

        for (auto const& field : typeDescriptor->fields)
        {
            auto fieldTypeDesc = TypeRegistry::get().findType(field.fieldTypeId);
            void const* fieldValue = field.getRawPtr(instance);
            renderField(field.name, fieldTypeDesc, fieldValue);
        }

        for (auto const& property : typeDescriptor->properties)
        {
            auto propertyTypeDesc = TypeRegistry::get().findType(property.propertyTypeId);
            void const* propertyValue = property.getter ? property.getter(instance) : nullptr;
            renderField(property.name, propertyTypeDesc, propertyValue);
        }
    }

    void renderObjectToConsole(TypeDescriptor const* typeDescriptor, void const* instance, ConsoleWriteOptions const& options)
    {
        if (options.showSections)
        {
            writeObject(typeDescriptor, instance, 0);
        }
        else
        {
            Console::writeLine(typeDescriptor->name);
            writeObjectCompact(typeDescriptor, instance, options);
        }
    }

    void renderValueToConsole(TypeDescriptor const* typeDescriptor, void const* ptr)
    {
        if (typeDescriptor == nullptr)
        {
            Console::write("<null>");
            return;
        }

        if (typeDescriptor->isClass())
        {
            writeObject(typeDescriptor, ptr, 0);
            return;
        }

        if (typeDescriptor->isVector())
        {
            usize count = typeDescriptor->getVectorSize(ptr);
            Console::writeLine("[count={}]", static_cast<uint64>(count));

            auto* elemType = TypeRegistry::get().findType(typeDescriptor->vectorElementTypeId);

            // Vector<uint8> rendering is handled by callers when needed; here we preview non-byte vectors
            if (elemType != nullptr && typeDescriptor->vectorElementTypeId != MOSAIC_TYPE_ID(uint8))
            {
                usize preview = (count > 10) ? 10 : count;
                Console::IndentScope s;
                for (usize i = 0; i < preview; ++i)
                {
                    Console::write("[{}] ", static_cast<uint64>(i));
                    void const* elemPtr = typeDescriptor->getVectorElementPointer(ptr, i);

                    if (elemType->isClass())
                    {
                        Console::writeLine(elemType->name);
                        Console::IndentScope ss;
                        writeObject(elemType, elemPtr, 1);
                    }
                    else
                    {
                        writeValue(elemType, elemPtr);
                        Console::writeLine();
                    }
                }
                if (count > preview)
                {
                    Console::writeLine("...");
                }
            }

            return;
        }

        writeValue(typeDescriptor, ptr);
    }

    void renderTypeToConsole(TypeDescriptor const* typeDescriptor, bool showQualified)
    {
        if (typeDescriptor == nullptr)
        {
            Console::writeLine("Type not found");
            return;
        }

        Console::write("Type Name: ");
        Console::write(showQualified ? typeDescriptor->qualifiedName : typeDescriptor->name);
        Console::writeLine();
        Console::writeLine("Type ID: {}", static_cast<uint64>(typeDescriptor->typeId.value));

        if (typeDescriptor->isEnum())
        {
            Console::writeLine("Enum Values:");
            Console::IndentScope scope;
            if (typeDescriptor->enumValues.isEmpty())
            {
                Console::writeLine("(none)");
            }
            else
            {
                for (auto const& ev : typeDescriptor->enumValues)
                {
                    Console::write(ev.name);
                    Console::write(" = ");
                    Console::writeLine("{}", ev.value);
                }
            }
            Console::writeLine("");
        }

        Console::writeLine("Attributes:");
        {
            Console::IndentScope scope;
            if (typeDescriptor->attributes.isEmpty())
            {
                Console::writeLine("(none)");
            }
            else
            {
                for (auto const& [key, attr] : typeDescriptor->attributes)
                {
                    Console::write(key);
                    Console::write(": ");
                    Console::writeLine(attr.getValueAsString());
                }
            }
        }

        Console::writeLine("Fields:");
        {
            Console::IndentScope scope;
            if (typeDescriptor->fields.isEmpty())
            {
                Console::writeLine("(none)");
            }
            else
            {
                for (auto const& f : typeDescriptor->fields)
                {
                    String fieldType;

                    if (auto const* fd = TypeRegistry::get().findType(f.fieldTypeId))
                    {
                        fieldType = showQualified ? fd->qualifiedName : fd->name;
                    }
                    else
                    {
                        fieldType = TypeRegistry::get().getTypeNameFromId(f.fieldTypeId);
                    }
                    Console::write(f.name);
                    Console::write(": ");
                    Console::writeLine(fieldType);

                    if (auto defAttr = AttributeHelpers::findAttribute(f.attributes, "Default"))
                    {
                        Console::IndentScope ss;
                        Console::write("Default: ");
                        Console::writeLine(defAttr->getValueAsString());
                    }
                }
            }
        }

        if (typeDescriptor->isClass())
        {
            Console::writeLine("Properties:");
            Console::IndentScope scope;
            if (typeDescriptor->properties.isEmpty())
            {
                Console::writeLine("(none)");
            }
            else
            {
                for (auto const& p : typeDescriptor->properties)
                {
                    String propType;

                    if (auto const* pd = TypeRegistry::get().findType(p.propertyTypeId))
                    {
                        propType = showQualified ? pd->qualifiedName : pd->name;
                    }
                    else
                    {
                        propType = TypeRegistry::get().getTypeNameFromId(p.propertyTypeId);
                    }
                    Console::write(p.name);
                    Console::write(": ");
                    Console::write(propType);

                    if (p.isReadOnly)
                    {
                        Console::write(" (read-only)");
                    }
                    Console::writeLine();
                }
            }
        }
    }

    String encodeVectorUint8ToBase64(TypeDescriptor const* vectorType, void const* vecPtr)
    {
        StringBuilder out;
        writeBase64FromVectorUint8(vectorType, vecPtr, out);
        return out.takeString();
    }

    Result<usize, String> deserializeDataFromBinary(uint64 id, Stream& stream)
    {
        auto ds = MOSAIC_SERVICE(Data::DataService);
        if (ds == nullptr)
        {
            return makeError<usize, String>("DataService not available");
        }

        auto* existing = ds->getHandle(id);

        if (existing == nullptr)
        {
            return makeError("Handle not found");
        }

        auto* typeDescriptor = TypeRegistry::get().findType(existing->getType().typeId);

        if (typeDescriptor == nullptr)
        {
            return makeError("Type not found");
        }

        StreamReader reader(stream);
        uint64 bytesRead = readBinary(typeDescriptor, existing->getDecoder()->getMutableData(), reader);
        return bytesRead;
    }

    Result<usize, String> deserializeDataFromJson(uint64 id, Stream& stream)
    {
        auto ds = MOSAIC_SERVICE(Data::DataService);
        if (ds == nullptr)
        {
            return makeError<usize, String>("DataService not available");
        }

        auto* existing = ds->getHandle(id);

        if (existing == nullptr)
        {
            return makeError("Handle not found");
        }

        auto* typeDescriptor = TypeRegistry::get().findType(existing->getType().typeId);

        if (typeDescriptor == nullptr)
        {
            return makeError("Type not found");
        }

        int64 length = stream.getLength();
        int64 position = stream.getPosition();
        int64 remainingLength = length - position;
        if (remainingLength < 0)
        {
            remainingLength = 0;
        }

        String content;
        content.resize(static_cast<usize>(remainingLength));
        if (remainingLength > 0)
        {
            stream.read(content.asMutablePointer(), content.getCount());
        }

        nlohmann::json json = nlohmann::json::parse(std::string(content.asPointer(), content.getCount()), nullptr, false);

        if (json.is_discarded())
        {
            return makeError("Invalid JSON");
        }

        if (!readJsonValue(typeDescriptor, existing->getDecoder()->getMutableData(), json))
        {
            return makeError("Failed to read JSON data");
        }

        return static_cast<usize>(content.getCount());
    }
}
