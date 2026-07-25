#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/TypeInfo/TypeId.hpp"
#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Data/FileExtension.hpp"

namespace Mosaic::Data
{
    struct DataType final
    {
        TypeId typeId;
        FileExtension extension;

        String mime;
        String uti;

        bool operator==(DataType const& other) const noexcept
        {
            if (typeId != other.typeId)
            {
                return false;
            }

            if (!extension.isEmpty() && !other.extension.isEmpty() && extension != other.extension)
            {
                return false;
            }

            if (!mime.isEmpty() && !other.mime.isEmpty() && mime != other.mime)
            {
                return false;
            }

            if (!uti.isEmpty() && !other.uti.isEmpty() && uti != other.uti)
            {
                return false;
            }

            return true;
        }

        bool operator!=(DataType const& other) const noexcept
        {
            return !(*this == other);
        }

        static Vector<DataType> make(TypeId typeId, Vector<FileExtension> const& extensions)
        {
            Vector<DataType> results;
            results.reserve(extensions.getCount());

            for (auto const& extension : extensions)
            {
                results.append(DataType{
                    .typeId = typeId,
                    .extension = extension,
                });
            }

            return results;
        }

        static Vector<DataType> make(TypeId typeId, std::initializer_list<String> extensions)
        {
            Vector<FileExtension> results;
            results.reserve(extensions.size());

            for (auto const& extension : extensions)
            {
                results.append(FileExtension{extension});
            }

            return make(typeId, results);
        }
    };
}
