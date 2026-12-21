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
#include <SofaImGui/LogMessageStore.h>

#include <algorithm>

namespace sofaimgui
{

LogMessageStore& LogMessageStore::getInstance()
{
    static LogMessageStore store;
    return store;
}

void LogMessageStore::doProcess(Message& message)
{
    auto storedMessage = std::make_shared<Message>(message);
    std::lock_guard<std::mutex> lock(m_mutex);
    m_messages.push_back(std::move(storedMessage));
}

std::vector<LogMessageStore::MessagePtr> LogMessageStore::snapshot() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_messages;
}

std::size_t LogMessageStore::size() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_messages.size();
}

std::pair<std::size_t, LogMessageStore::Message::Type>
LogMessageStore::highestTypeSince(std::size_t firstIndex) const
{
    std::lock_guard<std::mutex> lock(m_mutex);

    auto highestType = Message::Info;
    const auto start = std::min(firstIndex, m_messages.size());
    for (auto index = start; index < m_messages.size(); ++index)
        highestType = std::max(highestType, m_messages[index]->type());

    return {m_messages.size(), highestType};
}

} // namespace sofaimgui
