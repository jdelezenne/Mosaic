#pragma once

#include "Mosaic/Core/Array.hpp"

namespace Mosaic::Math
{
    // Component types
    enum class ComponentType : uint32
    {
        Int8,
        UInt8,
        Int16,
        UInt16,
        UInt32,
        Float32,
    };

    // Accessor types
    enum class AccessorType : uint32
    {
        Scalar = 1,
        Vector2 = 2,
        Vector3 = 3,
        Vector4 = 4,
        Matrix2 = 4,
        Matrix3 = 9,
        Matrix4 = 16
    };

    // Mathematical primitives
    template <typename T, size_t N>
    struct Vector
    {
        Array<T, N> data;

        static constexpr Vector<T, N> zero()
        {
            return {};
        }
        static constexpr Vector<T, N> one()
        {
            Vector<T, N> result;

            for (size_t i = 0; i < N; ++i)
            {
                result.data[i] = static_cast<T>(1);
            }

            return result;
        }

        T& operator[](size_t i)
        {
            return data[i];
        }
        const T& operator[](size_t i) const
        {
            return data[i];
        }

        bool operator==(const Vector<T, N>& other) const
        {
            return data == other.data;
        }

        Vector<T, N> operator+(const Vector<T, N>& other) const
        {
            Vector<T, N> result;

            for (size_t i = 0; i < N; ++i)
            {
                result.data[i] = data[i] + other.data[i];
            }

            return result;
        }

        Vector<T, N> operator-(const Vector<T, N>& other) const
        {
            Vector<T, N> result;

            for (size_t i = 0; i < N; ++i)
            {
                result.data[i] = data[i] - other.data[i];
            }

            return result;
        }

        Vector<T, N> operator*(T scalar) const
        {
            Vector<T, N> result;

            for (size_t i = 0; i < N; ++i)
            {
                result.data[i] = data[i] * scalar;
            }

            return result;
        }
    };

    using Vector2 = Vector<float, 2>;
    using Vector3 = Vector<float, 3>;
    using Vector4 = Vector<float, 4>;

    template <typename T, size_t Rows, size_t Cols>
    struct Matrix
    {
        Array<T, Rows * Cols> data;  // Column-major storage

        static constexpr Matrix<T, Rows, Cols> identity()
        {
            Matrix<T, Rows, Cols> result{};
            // Set diagonal elements to 1
            for (size_t i = 0; i < Rows && i < Cols; ++i)
            {
                result.data[i * Rows + i] = static_cast<T>(1);
            }

            return result;
        }

        static constexpr Matrix<T, Rows, Cols> zero()
        {
            return {};
        }

        T& operator()(size_t row, size_t col)
        {
            return data[col * Rows + row];
        }

        const T& operator()(size_t row, size_t col) const
        {
            return data[col * Rows + row];
        }

        bool operator==(const Matrix<T, Rows, Cols>& other) const
        {
            return data == other.data;
        }

        // Matrix multiplication (only for square matrices for now)
        template <size_t OtherCols>
        Matrix<T, Rows, OtherCols> operator*(const Matrix<T, Cols, OtherCols>& other) const
        {
            Matrix<T, Rows, OtherCols> result = Matrix<T, Rows, OtherCols>::zero();

            for (size_t row = 0; row < Rows; ++row)
            {
                for (size_t col = 0; col < OtherCols; ++col)
                {
                    for (size_t k = 0; k < Cols; ++k)
                    {
                        result(row, col) += (*this)(row, k) * other(k, col);
                    }
                }
            }

            return result;
        }
    };

    using Matrix4x4 = Matrix<float, 4, 4>;
    using Matrix3x3 = Matrix<float, 3, 3>;
    using Matrix2x2 = Matrix<float, 2, 2>;

    struct Quaternion
    {
        float x, y, z, w;

        static constexpr Quaternion identity()
        {
            return {0.0f, 0.0f, 0.0f, 1.0f};
        }

        bool operator==(const Quaternion& other) const
        {
            return x == other.x && y == other.y && z == other.z && w == other.w;
        }

        Quaternion operator*(const Quaternion& other) const
        {
            return {
                w * other.x + x * other.w + y * other.z - z * other.y,
                w * other.y - x * other.z + y * other.w + z * other.x,
                w * other.z + x * other.y - y * other.x + z * other.w,
                w * other.w - x * other.x - y * other.y - z * other.z};
        }

        Matrix4x4 toMatrix() const;
    };
}
