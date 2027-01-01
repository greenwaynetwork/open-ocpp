/*
Copyright (c) 2020 Cedric Jimenez
This file is part of OpenOCPP.

OpenOCPP is free software: you can redistribute it and/or modify
it under the terms of the GNU Lesser General Public License as published by
the Free Software Foundation, either version 2.1 of the License, or
(at your option) any later version.

OpenOCPP is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public License
along with OpenOCPP. If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef STABLEDATETIME_H
#define STABLEDATETIME_H

#include "DateTime.h"

#include <chrono>
#include <thread>

namespace ocpp
{
namespace types
{

/**
 * @brief Get the current date and time, in the first half of a second
 *
 *        The tests compute their expected values from this date with a resolution
 *        of 1 second, while the tested code reads the clock again later : both must
 *        read the same second. When the current second is about to end, this
 *        function waits for the beginning of the next one
 * @return Current date and time
 */
inline DateTime stableDateTimeNow()
{
    // Position inside the current second
    const auto since_epoch = std::chrono::system_clock::now().time_since_epoch();
    const auto position    = std::chrono::duration_cast<std::chrono::milliseconds>(since_epoch) % std::chrono::seconds(1);
    if (position >= std::chrono::milliseconds(500))
    {
        // Wait for the beginning of the next second
        std::this_thread::sleep_for(std::chrono::seconds(1) - position + std::chrono::milliseconds(5));
    }
    return DateTime::now();
}

} // namespace types
} // namespace ocpp

#endif // STABLEDATETIME_H
