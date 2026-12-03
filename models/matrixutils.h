/*
 * This file is part of Perastage.
 * Copyright (C) 2025 Luisma Peramato
 *
 * Perastage is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Perastage is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Perastage. If not, see <https://www.gnu.org/licenses/>.
 */
#pragma once

#include <string>
#include <array>
#include <algorithm>
#include <sstream>
#include <cmath>
#include <vector>
#include <limits>
#include <iomanip>
#include <locale>
#include "types.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif



// Utility functions for handling 4x3 transformation matrices
namespace MatrixUtils {

    namespace detail {
        using Direction = std::array<double, 3>;

        inline double Dot(const Direction& a, const Direction& b)
        {
            return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        }

        inline Direction Cross(const Direction& a, const Direction& b)
        {
            return {a[1] * b[2] - a[2] * b[1],
                    a[2] * b[0] - a[0] * b[2],
                    a[0] * b[1] - a[1] * b[0]};
        }

        inline double Length(const Direction& axis)
        {
            return std::hypot(axis[0], axis[1], axis[2]);
        }

        inline Direction Normalize(Direction axis)
        {
            const double length = Length(axis);
            if (length == 0.0 || !std::isfinite(length))
                return {};
            for (double& value : axis)
                value /= length;
            return axis;
        }

        inline Direction UnitDirection(const std::array<float, 3>& axis)
        {
            return Normalize({axis[0], axis[1], axis[2]});
        }

        inline std::array<float, 3> ToFloat(const Direction& axis)
        {
            return {static_cast<float>(axis[0]), static_cast<float>(axis[1]),
                    static_cast<float>(axis[2])};
        }

        inline double WrapDegrees(double degrees)
        {
            const double wrapped = std::remainder(degrees, 360.0);
            if (wrapped == 180.0)
                return -180.0;
            return wrapped == 0.0 ? 0.0 : wrapped;
        }
    }

    inline std::array<float, 3> ExtractScale(const Matrix& m)
    {
        const auto length = [](const std::array<float, 3>& axis) {
            return static_cast<float>(detail::Length({axis[0], axis[1], axis[2]}));
        };
        return {length(m.u), length(m.v), length(m.w)};
    }

    inline bool HasFiniteBasis(const Matrix& m)
    {
        const auto finite = [](const auto& axis) {
            return std::all_of(axis.begin(), axis.end(),
                               [](float value) { return std::isfinite(value); });
        };
        return finite(m.u) && finite(m.v) && finite(m.w);
    }

    // Extract the proper orthonormal frame using X, then Y. Reflection and
    // shear remain in the residual, not in this frame.
    inline Matrix ExtractOrientation(const Matrix& m)
    {
        if (!HasFiniteBasis(m))
            return {};
        auto x = detail::UnitDirection(m.u);
        const auto y = detail::UnitDirection(m.v);
        const auto z = detail::UnitDirection(m.w);
        constexpr double parallelTolerance = 1e-12;
        if (detail::Length(x) == 0.0) {
            const auto yzNormal = detail::Cross(y, z);
            if (detail::Length(yzNormal) > parallelTolerance) {
                x = detail::Normalize(yzNormal);
            } else {
                const auto& surviving = detail::Length(y) > 0.0 ? y : z;
                if (detail::Length(surviving) == 0.0)
                    return {};
                // A zero X column has no direction. Choose a stable
                // perpendicular from the surviving column.
                detail::Direction seed = std::abs(surviving[0]) < 0.9
                                             ? detail::Direction{1, 0, 0}
                                             : detail::Direction{0, 1, 0};
                const double projection = detail::Dot(seed, surviving);
                for (int i = 0; i < 3; ++i)
                    seed[i] -= projection * surviving[i];
                x = detail::Normalize(seed);
            }
        }

        auto normal = detail::Cross(x, y);
        if (detail::Length(normal) <= parallelTolerance) {
            normal = detail::Cross(detail::Cross(x, z), x);
            if (detail::Length(normal) <= parallelTolerance) {
                const detail::Direction seed = std::abs(x[2]) < 0.9
                                                   ? detail::Direction{0, 0, 1}
                                                   : detail::Direction{0, 1, 0};
                normal = detail::Cross(detail::Cross(x, seed), x);
            }
        }
        normal = detail::Normalize(normal);
        return {detail::ToFloat(x), detail::ToFloat(detail::Cross(normal, x)),
                detail::ToFloat(normal), {}};
    }

    // Parse a matrix string which can be either the MVR 4x3 format
    // MVR stores the three basis columns and origin as four triples.
    // GDTF stores four rows; the fourth column holds the translation.
    inline bool ParseMatrix(const std::string& text, Matrix& outMatrix)
    {
        std::string cleaned;
        cleaned.reserve(text.size());
        for (char c : text) {
            if (c == '{' || c == '}' || c == ',')
                cleaned.push_back(' ');
            else
                cleaned.push_back(c);
        }

        std::stringstream ss(cleaned);
        ss.imbue(std::locale::classic());
        std::vector<float> values;
        double v;
        while (ss >> v) {
            if (!std::isfinite(v) || std::abs(v) > std::numeric_limits<float>::max()) return false;
            values.push_back(static_cast<float>(v));
        }
        if (!ss.eof()) return false;

        if (values.size() == 16) {
            // GDTF 4x4 matrix. Translation is stored in the fourth column
            outMatrix.u = std::array<float, 3>{ values[0], values[4], values[8] };
            outMatrix.v = std::array<float, 3>{ values[1], values[5], values[9] };
            outMatrix.w = std::array<float, 3>{ values[2], values[6], values[10] };
            outMatrix.o = std::array<float, 3>{ values[3], values[7], values[11] };
            return true;
        } else if (values.size() == 12) {
            // MVR 4x3 matrix in column-major order
            outMatrix.u = std::array<float, 3>{ values[0], values[1], values[2] };
            outMatrix.v = std::array<float, 3>{ values[3], values[4], values[5] };
            outMatrix.w = std::array<float, 3>{ values[6], values[7], values[8] };
            outMatrix.o = std::array<float, 3>{ values[9], values[10], values[11] };
            return true;
        }

        return false;
    }

    // Active, right-handed Rz(yaw) * Ry(pitch) * Rx(roll), stored as columns.
    // Angles are in degrees and ordered yaw (Z), pitch (Y), roll (X).
    inline Matrix EulerToMatrix(double yawDeg, double pitchDeg, double rollDeg)
    {
        if (!std::isfinite(yawDeg) || !std::isfinite(pitchDeg) ||
            !std::isfinite(rollDeg))
            return {};
        constexpr double toRad = M_PI / 180.0;
        const double yaw = detail::WrapDegrees(yawDeg) * toRad;
        const double pitch = detail::WrapDegrees(pitchDeg) * toRad;
        const double roll = detail::WrapDegrees(rollDeg) * toRad;
        const double cy = std::cos(yaw), sy = std::sin(yaw);
        const double cp = std::cos(pitch), sp = std::sin(pitch);
        const double cr = std::cos(roll), sr = std::sin(roll);

        return {detail::ToFloat({cy * cp, sy * cp, -sp}),
                detail::ToFloat({cy * sp * sr - sy * cr, sy * sp * sr + cy * cr, cp * sr}),
                detail::ToFloat({cy * sp * cr + sy * sr, sy * sp * cr - cy * sr, cp * cr}),
                {}};
    }

    inline std::array<double, 3> MatrixToEuler(const Matrix& m)
    {
        const Matrix r = ExtractOrientation(m);
        const double horizontal = std::hypot(static_cast<double>(r.u[0]), r.u[1]);
        const double pitch = std::atan2(-static_cast<double>(r.u[2]), horizontal);
        // Keep yaw zero at either gimbal pole; retain the combined roll.
        constexpr double singularTolerance = 1e-8;
        const bool singular = horizontal <= singularTolerance;
        const double yaw = singular ? 0.0 : std::atan2(static_cast<double>(r.u[1]), r.u[0]);
        const double roll = singular ? std::atan2(-static_cast<double>(r.w[1]), r.v[1])
                                     : std::atan2(static_cast<double>(r.v[2]), r.w[2]);
        constexpr double toDeg = 180.0 / M_PI;
        return {detail::WrapDegrees(yaw * toDeg), pitch == 0.0 ? 0.0 : pitch * toDeg,
                detail::WrapDegrees(roll * toDeg)};
    }

    // Convert matrix to the MVR 4x3 string representation
    inline std::string FormatMatrix(const Matrix& m)
    {
        std::ostringstream ss;
        ss.imbue(std::locale::classic());
        ss << std::setprecision(std::numeric_limits<float>::max_digits10);
        ss << "{" << m.u[0] << "," << m.u[1] << "," << m.u[2] << "}"
           << "{" << m.v[0] << "," << m.v[1] << "," << m.v[2] << "}"
           << "{" << m.w[0] << "," << m.w[1] << "," << m.w[2] << "}"
           << "{" << m.o[0] << "," << m.o[1] << "," << m.o[2] << "}";
        return ss.str();
    }

    inline Matrix Identity()
    {
        return Matrix{};
    }

    inline Matrix Multiply(const Matrix& a, const Matrix& b)
    {
        Matrix r;
        for (int i = 0; i < 3; ++i) {
            r.u[i] = a.u[i] * b.u[0] + a.v[i] * b.u[1] + a.w[i] * b.u[2];
            r.v[i] = a.u[i] * b.v[0] + a.v[i] * b.v[1] + a.w[i] * b.v[2];
            r.w[i] = a.u[i] * b.w[0] + a.v[i] * b.w[1] + a.w[i] * b.w[2];
            r.o[i] = a.u[i] * b.o[0] + a.v[i] * b.o[1] + a.w[i] * b.o[2] + a.o[i];
        }
        return r;
    }

    inline Matrix TransposeOrientation(const Matrix& r)
    {
        return {{r.u[0], r.v[0], r.w[0]}, {r.u[1], r.v[1], r.w[1]},
                {r.u[2], r.v[2], r.w[2]}, {}};
    }

    // Left rotation of the full affine basis preserves scale, shear and reflection.
    // Translation stays fixed; pivot operations update it separately.
    inline Matrix RotateBasis(const Matrix& source, const Matrix& rotation)
    {
        if (!HasFiniteBasis(source) || !HasFiniteBasis(rotation))
            return source;
        const Matrix basis{source.u, source.v, source.w, {}};
        Matrix result = Multiply(rotation, basis);
        if (!HasFiniteBasis(result))
            return source;
        result.o = source.o;
        return result;
    }

    // Replace orientation R by rotation Q while retaining the residual R^T * A.
    inline Matrix ReplaceOrientation(const Matrix& source, const Matrix& rotation)
    {
        const Matrix current = ExtractOrientation(source);
        if (current.u == rotation.u && current.v == rotation.v && current.w == rotation.w)
            return source;
        return RotateBasis(source, Multiply(rotation, TransposeOrientation(current)));
    }

} // namespace MatrixUtils
