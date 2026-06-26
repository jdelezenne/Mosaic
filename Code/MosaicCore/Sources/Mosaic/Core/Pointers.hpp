#pragma once

#include "Mosaic/Core/Types.hpp"

#include <memory>

namespace Mosaic
{
    template <typename T, typename Deleter = std::default_delete<T>>
    using UniquePtr = std::unique_ptr<T, Deleter>;

    template <typename T>
    using SharedPtr = std::shared_ptr<T>;

    template <typename T>
    using WeakPtr = std::weak_ptr<T>;

	/// @brief Create a Mosaic::UniquePtr for non-array types
	template <typename T, typename... Args>
	UniquePtr<T> makeUnique(Args&&... args)
	{
		return std::make_unique<T>(std::forward<Args>(args)...);
	}

	/// @brief Create a Mosaic::UniquePtr for arrays with unknown bound
	template <typename T>
	UniquePtr<T[]> makeUnique(usize count)
	{
		return std::make_unique<T[]>(count);
	}

	/// @brief Create a Mosaic::SharedPtr
	template <typename T, typename... Args>
	SharedPtr<T> makeShared(Args&&... args)
	{
		return std::make_shared<T>(std::forward<Args>(args)...);
	}
}
