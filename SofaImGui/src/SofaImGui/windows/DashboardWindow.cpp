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

#include "IconsFontAwesome6.h"
#include <SofaImGui/windows/DashboardWindow.h>
#include <SofaImGui/widgets/Widgets.h>
#include <SofaImGui/widgets/DataWidget.h>
#include <imgui_internal.h>

#include <vector>


namespace sofaimgui::windows {

DashboardWindow::DashboardWindow(const std::string& name)
    : BaseWindow(name)
{
    m_enabledWorkbenches = Workbench::LIVE_CONTROL | Workbench::SIMULATION_MODE;
    m_defaultWorkbenches = 0;
}

std::string DashboardWindow::getDescription()
{
    return "Simulation data viewer.";
}

void DashboardWindow::internalShowWindow()
{
    showInfoMessage("Drag and drop data to this window (e.g. from component or node window).");
    showOptionButtons();
    showGUIData();

    // Fill the available window space with an invisible item defining a area to drop data
    ImVec2 dropRegion = ImGui::GetContentRegionAvail();
    ImGui::Dummy(ImVec2(dropRegion.x, fmax(ImGui::GetFrameHeightWithSpacing() * 5, dropRegion.y)));

    // Check drop
    models::guidata::GUIData::SPtr droppedData = getDroppedGUIData();
    if (droppedData && droppedData->isValid())
        changeGUIDataGroup(droppedData, droppedData->getData()->getOwner()->getPathName());

    if (ImGui::IsItemClicked(ImGuiMouseButton_Right))
        ImGui::OpenPopup("##DashboardContextMenu");

    if (ImGui::BeginPopup("##DashboardContextMenu"))
    {
        addDashbordContextMenu();
        ImGui::EndPopup();
    }
}

void DashboardWindow::showGUIData()
{
    ImGui::Spacing();
    std::vector<models::guidata::GUIData::SPtr> dataToRemove;
    int k = 0;
    for (auto& itGroup : m_groupedGUIData)
    {
        ImGui::PushID(k++);
        std::string groupName = itGroup.first;

        if (m_expandAll)
            ImGui::SetNextItemOpen(true);
        if (m_collapseAll)
            ImGui::SetNextItemOpen(false);

        if (ImGui::CollapsingHeader(groupName.empty()? "Misc": groupName.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) // Group title
        {
            ImGui::Indent();

            if (ImGui::BeginTable("GUIDataTable", 5, ImGuiTableFlags_NoBordersInBody | ImGuiTableFlags_SizingStretchProp))
            {
                static ImGuiTableColumnFlags flags = ImGuiTableColumnFlags_NoHide;
                ImGui::TableSetupColumn("##Message", flags | ImGuiTableColumnFlags_WidthFixed);
                ImGui::TableSetupColumn("##Name", flags | ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("##Separator", flags | ImGuiTableColumnFlags_WidthFixed);
                ImGui::TableSetupColumn("##Data", flags | ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("##Remove", flags | ImGuiTableColumnFlags_WidthFixed);

                int i = 0;
                for (models::guidata::GUIData::SPtr data : itGroup.second)
                {
                    ImGui::PushID(i++);
                    if (!showWidget(data))
                        dataToRemove.push_back(data);
                    ImGui::PopID();
                }

                ImGui::EndTable();
            }

            ImGui::Unindent();
        }
        ImGui::PopID();
    }

    for (const auto& data : dataToRemove)
        removeGUIData(data);
}

bool DashboardWindow::showWidget(models::guidata::GUIData::SPtr data)
{
    bool keep = true;
    bool hasOwner = false;

    if (data && data->isValid())
    {
        if (auto* component = data->getData()->getOwner()->toBaseComponent())
        {
            if (component->getContext()!=sofa::core::objectmodel::BaseContext::getDefault())
                hasOwner = true;
        }
        else if (auto* node = data->getData()->getOwner()->toBaseNode())
        {
            if (node->getContext()!=sofa::core::objectmodel::BaseContext::getDefault())
                hasOwner = true;
        }
    }

    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();

    // Warning message
    {
        if (!hasOwner)
        {
            ImGui::Text(ICON_FA_TRIANGLE_EXCLAMATION);
            ImGui::SetItemTooltip("Data is not used in the simulation");
        }
        else
            ImGui::Dummy(ImGui::CalcTextSize(ICON_FA_TRIANGLE_EXCLAMATION));
    }

    ImGui::TableNextColumn();

    // Data name
    if (data)
    {
        ImGui::Text("%s ", data->getLabel().c_str()); // Value description
        ImGui::SetItemTooltip("%s", data->getHelp().c_str());
    }

    ImGui::TableNextColumn();

    // Separator
    {
        ImGui::AlignTextToFramePadding();
        ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
    }

    ImGui::TableNextColumn();

    // Data widget
    if (data && data->isValid())
    {
        sofaimgui::widgets::showWidget(*data->getData());
    }

    ImGui::TableNextColumn();

    // Remove button
    {
        if (ImGui::TableGetHoveredRow() == ImGui::TableGetRowIndex())
        {
            if (sofaimgui::widgets::Button(ICON_FA_TRASH_CAN))
                keep = false;
            ImGui::SetItemTooltip("Remove from Drashboard");
        }
        else
            ImGui::Dummy(ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight()));
    }

    ImGui::TableNextRow();
    return keep;
}

void DashboardWindow::showOptionButtons()
{
    m_expandAll = sofaimgui::widgets::Button(ICON_FA_EXPAND);
    ImGui::SetItemTooltip("Expand all");
    ImGui::SameLine();

    m_collapseAll = sofaimgui::widgets::Button(ICON_FA_COMPRESS);
    ImGui::SetItemTooltip("Collapse all");
    ImGui::SameLine();

    ImGui::SeparatorEx(ImGuiSeparatorFlags_Vertical);
    ImGui::SameLine();

    if (sofaimgui::widgets::Button(ICON_FA_BROOM))
        clearGUIData();
    ImGui::SetItemTooltip("Clear Dashboard");
}

void DashboardWindow::addDashbordContextMenu()
{
    bool disable = m_GUIData.empty();
    if (disable)
        ImGui::BeginDisabled();

    if (ImGui::MenuItem("Clear Dashboard"))
        clearGUIData();

    if (disable)
        ImGui::EndDisabled();
}

} // namespace sofaimgui::windows
