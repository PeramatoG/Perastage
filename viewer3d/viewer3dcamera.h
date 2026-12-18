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
/*
 * File: viewer3dcamera.h
 * Author: Luisma Peramato
 * License: GNU General Public License version 3 or later
 * Description: Orbital camera for 3D navigation around a target point.
 */

#pragma once

#include <array>

class Viewer3DCamera
{
public:
    Viewer3DCamera();
    ~Viewer3DCamera();

    // Applies the view transformation using gluLookAt
    void Apply() const;

    // Adjusts yaw and pitch angles
    void Orbit(float deltaYaw, float deltaPitch);

    // Zooms in or out. When zooming in beyond the minimum
    // distance the camera keeps moving forward in the
    // viewing direction.
    void Zoom(float deltaDistance);

    // Moves the target point laterally (pan)
    void PanScreen(float horizontal, float vertical);
    void Pan(float deltaX, float deltaY);

    // Sets yaw and pitch directly
    void SetOrientation(float y, float p);

    // Sets the distance directly
    void SetDistance(float d);

    // Returns current distance
    float GetDistance() const;

    // Returns whether all active and target camera values are finite.
    bool IsValid() const;

    // Returns the current camera state for diagnostics.
    std::array<float, 12> GetStateForDiagnostics() const;

    // Synchronizes current camera state with interaction targets.
    void Update(float dt);

    float GetYaw() const { return yaw; }
    float GetPitch() const { return pitch; }
    float GetTargetX() const { return targetX; }
    float GetTargetY() const { return targetY; }
    float GetTargetZ() const { return targetZ; }
    // Sets the target point directly.
    void SetTarget(float x, float y, float z);

    // Desired/orbital target state driven by input handlers.
    float targetYaw;
    float targetPitch;
    float targetDistance;
    float targetTargetX;
    float targetTargetY;
    float targetTargetZ;

    // Resets camera to default orientation and target
    void Reset();

private:
    float yaw;       // Horizontal angle in degrees
    float pitch;     // Vertical angle in degrees
    float distance;  // Distance from target

    float targetX;   // Pan offset X
    float targetY;   // Pan offset Y
    float targetZ;   // Pan offset Z

    float minDistance;
    float maxDistance;

    // Normalizes target values and rejects non-finite camera state.
    void SanitizeTargetState(const char* source);
};
