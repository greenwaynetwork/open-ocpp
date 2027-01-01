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

#ifndef AUTHENTMANAGERSTUB_H
#define AUTHENTMANAGERSTUB_H

#include "IAuthentManager.h"

namespace ocpp
{
namespace chargepoint
{

/** @brief Authentication manager stub for unit tests */
class AuthentManagerStub : public IAuthentManager
{
  public:
    /** @brief Destructor */
    virtual ~AuthentManagerStub() { }

    /** @copydoc ocpp::types::ocpp16::AuthorizationStatus IAuthentManager::authorize(const std::string&, std::string&) */
    ocpp::types::ocpp16::AuthorizationStatus authorize(const std::string& id_tag, std::string& parent_id) override
    {
        (void)id_tag;
        (void)parent_id;
        return ocpp::types::ocpp16::AuthorizationStatus::Accepted;
    }

    /** @copydoc void IAuthentManager::update(const std::string&, const ocpp::types::ocpp16::IdTagInfo&) */
    void update(const std::string& id_tag, const ocpp::types::ocpp16::IdTagInfo& tag_info) override
    {
        (void)id_tag;
        (void)tag_info;
    }

    /** @copydoc ocpp::types::ocpp16::AuthorizationStatus IAuthentManager::iso15118Authorize(const std::string&) */
    ocpp::types::ocpp16::AuthorizationStatus iso15118Authorize(const std::string& token_id) override
    {
        (void)token_id;
        return ocpp::types::ocpp16::AuthorizationStatus::Accepted;
    }

    /** @copydoc void IAuthentManager::iso15118Update(const std::string&, const ocpp::types::ocpp16::IdTokenInfoType&) */
    void iso15118Update(const std::string& token_id, const ocpp::types::ocpp16::IdTokenInfoType& token_info) override
    {
        (void)token_id;
        (void)token_info;
    }
};

} // namespace chargepoint
} // namespace ocpp

#endif // AUTHENTMANAGERSTUB_H
