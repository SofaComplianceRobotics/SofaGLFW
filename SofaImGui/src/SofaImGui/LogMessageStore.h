/******************************************************************************
 *                 SOFA, Simulation Open-Framework Architecture                *
 *                    (c) 2006 INRIA, USTL, UJF, CNRS, MGH                     *
 *                                                                             *
 * This program is free software; you can redistribute it and/or modify it     *
 * under the terms of the GNU Lesser General Public License as published by    *
 * the Free Software Foundation; either version 2.1 of the License, or (at     *
 * your option) any later version.                                             *
 *                                                                             *
 * This program is distributed in the hope that it will be useful, but WITHOUT *
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or       *
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU Lesser General Public License *
 * for more details.                                                           *
 *                                                                             *
 * You should have received a copy of the GNU Lesser General Public License    *
 * along with this program. If not, see <http://www.gnu.org/licenses/>.        *
 ******************************************************************************/
#pragma once

#include <SofaImGui/config.h>

#include <sofa/helper/logging/Message.h>
#include <sofa/helper/logging/MessageHandler.h>

#include <cstddef>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace sofaimgui
{

class SOFAIMGUI_API LogMessageStore : public sofa::helper::logging::MessageHandler
{
public:
    using Message = sofa::helper::logging::Message;
    using MessagePtr = std::shared_ptr<const Message>;

    static LogMessageStore& getInstance();

    void doProcess(Message& message) override;
    std::string getName() const override { return "SofaImGuiLogMessageStore"; }

    std::vector<MessagePtr> snapshot() const;
    std::size_t size() const;
    std::pair<std::size_t, Message::Type> highestTypeSince(std::size_t firstIndex) const;

private:
    mutable std::mutex m_mutex;
    std::vector<MessagePtr> m_messages;
};

} // namespace sofaimgui
