/******************************************************************************
*                 SOFA, Simulation Open-Framework Architecture                *
*                    (c) 2006 INRIA, USTL, UJF, CNRS, MGH                     *
*                                                                             *
* This program is free software; you can redistribute it and/or modify it     *
* under the terms of the GNU General Public License as published by the Free  *
* Software Foundation; either version 2 of the License, or (at your option)   *
* any later version.                                                          *
*                                                                             *
* This program is distributed in the hope that it will be useful, but WITHOUT *
* ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or       *
* FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for    *
* more details.                                                               *
*                                                                             *
* You should have received a copy of the GNU General Public License along     *
* with this program. If not, see <http://www.gnu.org/licenses/>.              *
*******************************************************************************
* Authors: The SOFA Team and external contributors (see Authors.txt)          *
*                                                                             *
* Contact information: contact@sofa-framework.org                             *
******************************************************************************/

#include <GUIColors.h>
#include <SofaImGui/LogMessageStore.h>
#include <SofaImGui/windows/LogWindow.h>
#include <SofaImGui/windows/WindowsSettingsName.h>
#include <SofaImGui/ImGuiGUIEngine.h>
#include <SofaImGui/widgets/DataWidget.h>
#include <SofaImGui/widgets/Widgets.h>

#include <iomanip>
#include <sofa/helper/logging/LoggingMessageHandler.h>
#include <sofa/core/loader/SceneLoader.h>
#include <sofa/simulation/SceneLoaderFactory.h>
#include <sofa/simulation/Simulation.h>
#include <sofa/helper/AdvancedTimer.h>
#include <sofa/core/visual/VisualParams.h>
#include <sofa/component/visual/LineAxis.h>
#include <sofa/gui/common/BaseGUI.h>
#include <sofa/simulation/Node.h>

#include <imgui.h>
#include <nfd.h>
#include <IconsFontAwesome6.h>
#include <fstream>
#include <algorithm>

namespace sofaimgui::windows {

LogWindow::LogWindow(const std::string& name)
    : BaseWindow(name)
{
    FooterStatusBar::getInstance().setLogStatusCallback(
        [this]() {
            this->setOpen(true);
            ImGui::SetWindowFocus(this->getLabel().c_str());
        }
    );
}

std::string LogWindow::getDescription()
{
    return "Inspect the logs.";
}

void LogWindow::registerAndLoadWindowSettings()
{
    registerAndLoadWindowSetting(WS_LOG_AUTOSCROLL, m_ws_autoScroll, WindowsSettings::BOOL);
    registerAndLoadWindowSetting(WS_LOG_SHOWLOGLEVELONLY, m_ws_showLogLevelOnly, WindowsSettings::BOOL);
    registerAndLoadWindowSetting(WS_LOG_WRAPTEXT, m_ws_wrapText, WindowsSettings::BOOL);
}

void LogWindow::internalShowWindow()
{
    showButtons();
    showLogs();
}

void LogWindow::showButtons()
{
    showSettingsButton();

    ImGui::SameLine();

    showExportButton();

    ImGui::SameLine();
    ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
    ImGui::SameLine();

    showCopyLogButton();

    ImGui::SameLine();

    showClearButton();

    ImGui::SameLine();
    ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
    ImGui::SameLine();

    showLogLevelDropdown();
}

void LogWindow::showSettingsButton()
{
    if (sofaimgui::widgets::Button(ICON_FA_BARS))
        ImGui::OpenPopup("##LogSettings");

    if (ImGui::BeginPopup("##LogSettings"))
    {
        sofaimgui::widgets::CheckBox("Automatic scroll", &m_ws_autoScroll);
        sofaimgui::widgets::CheckBox("Log Level only", &m_ws_showLogLevelOnly);
        ImGui::SetItemTooltip("Only show the chosen log level instead of level and up");
        sofaimgui::widgets::CheckBox("Wrap text", &m_ws_wrapText);
        ImGui::EndPopup();
    }
}

void LogWindow::showLogLevelDropdown()
{
    ImGui::Text("Log Level:");

    ImGui::SameLine();

    int level = m_logLevel;
    if (sofaimgui::widgets::Combo("##LogLevel", &level, m_logLevelList, IM_ARRAYSIZE(m_logLevelList)))
        m_logLevel = sofa::helper::logging::Message::Type(level);
}

void LogWindow::showExportButton()
{
    if (sofaimgui::widgets::Button(ICON_FA_FILE_EXPORT))
    {
        nfdchar_t *outPath;
        const nfdresult_t result = NFD_SaveDialog(&outPath, nullptr, 0, nullptr, "log.txt");
        if (result == NFD_OKAY)
        {
            std::ofstream outputFile;
            outputFile.open(outPath, std::ios::out);

            if (outputFile.is_open())
            {
                std::stringstream s;
                messagesToStringStream(s);
                outputFile << s.rdbuf();
                outputFile.close();

            } else
            {
                msg_error(m_name) << "Failed to open the file " << outPath;
            }
            NFD_FreePath(outPath);
        }
    }
    ImGui::SetItemTooltip("Export Logs");
}

void LogWindow::showCopyLogButton()
{
    if (sofaimgui::widgets::Button(ICON_FA_COPY))
    {
        std::stringstream s;
        messagesToStringStream(s);
        ImGui::SetClipboardText(s.str().c_str());
    }

    ImGui::SetItemTooltip("Copy Logs");
}

void LogWindow::showClearButton()
{
    if (sofaimgui::widgets::Button(ICON_FA_BROOM))
        clearLogs();
    ImGui::SetItemTooltip("Clear Logs");
}

void LogWindow::showLogs()
{
    std::size_t nbRows = 0;
    ImGuiTableFlags tableFlags = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY;
    if (!m_ws_wrapText)
        tableFlags |= ImGuiTableFlags_ScrollX ;

    if (ImGui::BeginTable("logTable", 4, tableFlags))
    {
        static std::string messageToCopy;
        bool openMessageContextMenu = false;

        // Table setup
        ImGui::TableSetupColumn("logId", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("message type", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("sender", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("message", m_ws_wrapText? ImGuiTableColumnFlags_WidthStretch: ImGuiTableColumnFlags_WidthFixed);

        const auto messages = LogMessageStore::getInstance().snapshot();
        sofa::Index nbMessages = messages.size();
        const float messageNumberMaxSize = ImGui::CalcTextSize(std::to_string(nbMessages-m_firstMessageIndex).c_str()).x;

        sofa::Index i = 0;
        for (sofa::Index index = m_firstMessageIndex; index<nbMessages; index++)
        {
            const auto& message = *messages[index];

            if (message.type() < m_logLevel)
                continue;

            if (m_ws_showLogLevelOnly && message.type() != m_logLevel)
                continue;

            ImGui::TableNextRow();
            nbRows++;

            ImGui::TableNextColumn();

            { // Message index
                std::stringstream ss;
                ss << i++;
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetColorU32(ImGuiCol_TextDisabled));
                ImGui::TextAligned(1., messageNumberMaxSize, ss.str().c_str());
                ImGui::PopStyleColor();
            }

            ImGui::TableNextColumn();

            { // Message type
                constexpr auto writeMessageType = [](const sofa::helper::logging::Message::Type t)
                {
                    switch (t)
                    {
                    case sofa::helper::logging::Message::Advice     : return ImGui::TextColored(ImColor(COLOR_DARK_GREEN), "[SUGGESTION]");
                    case sofa::helper::logging::Message::Deprecated : return ImGui::TextColored(ImColor(COLOR_BLUE), "[DEPRECATED]");
                    case sofa::helper::logging::Message::Warning    : return ImGui::TextColored(ImColor(COLOR_ORANGE), "[WARNING]");
                    case sofa::helper::logging::Message::Info       : return ImGui::TextColored(ImGui::GetStyle().Colors[ImGuiCol_TextDisabled], "[INFO]");
                    case sofa::helper::logging::Message::Error      : return ImGui::TextColored(ImColor(COLOR_RED), "[ERROR]");
                    case sofa::helper::logging::Message::Fatal      : return ImGui::TextColored(ImColor(COLOR_RED), "[FATAL]");
                    case sofa::helper::logging::Message::TEmpty     : return ImGui::Text("[EMPTY]");
                    default: return;
                    }
                };
                writeMessageType(message.type());
            }

            ImGui::TableNextColumn();

            { // Message sender
                const auto& componentInfo = message.componentInfo();
                auto sender = componentInfo ? componentInfo->sender() : std::string("Unknown");
                auto* nfo = dynamic_cast<sofa::helper::logging::SofaComponentInfo*>(componentInfo.get());
                if (nfo)
                {
                    sender.append("(" + nfo->name() + ")");
                }
                ImGui::TextDisabled("[%s]", sender.c_str());
            }

            ImGui::TableNextColumn();

            { // Message
                std::string msgStr = message.message().str();

                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 0));
                ImGui::PushStyleColor(ImGuiCol_FrameBg, COLOR_TRANSPARENT);

                if (m_ws_wrapText)
                    ImGui::TextWrapped("%s", msgStr.c_str());
                else
                    ImGui::Text("%s", msgStr.c_str());

                if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
                {
                    openMessageContextMenu = true;
                    messageToCopy = msgStr;
                }

                ImGui::PopStyleColor();
                ImGui::PopStyleVar();
            }
        }

        static std::size_t lastNbRows = 0;
        if (m_ws_autoScroll && lastNbRows < nbRows)
        {
            ImGui::SetScrollHereY(1.0f);
        }
        lastNbRows = nbRows;

        ImGui::EndTable();

        if (openMessageContextMenu)
        {
            ImGui::OpenPopup("##MessageContextMenu");
        }

        if (ImGui::BeginPopup("##MessageContextMenu"))
        {
            addMessageContextMenu(messageToCopy);
            ImGui::EndPopup();
        }
    }
}

void LogWindow::clearLogs()
{
    m_firstMessageIndex = LogMessageStore::getInstance().size();
    FooterStatusBar::getInstance().clearLogStatus(m_firstMessageIndex);
}

void LogWindow::addMessageContextMenu(const std::string& message)
{
    bool disable = LogMessageStore::getInstance().size() == 0;
    if (disable)
        ImGui::BeginDisabled();

    if (ImGui::MenuItem("Copy line"))
        ImGui::SetClipboardText(message.c_str());

    if (disable)
        ImGui::EndDisabled();
}

void LogWindow::messagesToStringStream(std::stringstream& output)
{
    static std::unordered_map<sofa::helper::logging::Message::Type, std::string> labelMap {
                                                                                          {sofa::helper::logging::Message::Advice, "SUGGESTION"},
                                                                                          {sofa::helper::logging::Message::Deprecated, "DEPRECATED"},
                                                                                          {sofa::helper::logging::Message::Warning, "WARNING"},
                                                                                          {sofa::helper::logging::Message::Info, "INFO"},
                                                                                          {sofa::helper::logging::Message::Error, "ERROR"},
                                                                                          {sofa::helper::logging::Message::Fatal, "FATAL"},
                                                                                          {sofa::helper::logging::Message::TEmpty, "EMPTY"},
                                                                                          };

    const auto messages = LogMessageStore::getInstance().snapshot();
    const auto firstMessageIndex = std::min<std::size_t>(m_firstMessageIndex, messages.size());
    for (auto index = firstMessageIndex; index < messages.size(); ++index)
    {
        const auto& message = *messages[index];
        const auto& componentInfo = message.componentInfo();
        const auto sender = componentInfo ? componentInfo->sender() : std::string("Unknown");
        output << "[" << labelMap[message.type()] << "] [" << sender << "] ";
        output << message.messageAsString() << std::endl;
    }
}

} // namespace
