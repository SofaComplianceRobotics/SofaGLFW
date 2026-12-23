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
#include <sofa/type/Quat.h>

#include <SofaImGui/widgets/Widgets.h>
#include <SofaImGui/windows/PlottingWindow.h>
#include <SofaImGui/windows/WindowsSettingsName.h>

#include <imgui_internal.h>
#include <IconsFontAwesome6.h>

#include <iostream>
#include <fstream>
#include <algorithm>
#include <nfd.h>

namespace sofaimgui::windows {

PlottingWindow::PlottingWindow(const std::string& name)
    : BaseWindow(name)
{
    m_enabledWorkbenches = Workbench::LIVE_CONTROL | Workbench::SIMULATION_MODE;
    m_windowFlags = ImGuiWindowFlags_NoScrollbar;
}

std::string PlottingWindow::getDescription()
{
    return "Plot data over time.";
}

void PlottingWindow::onBeginSimulationLoad()
{
    BaseWindow::onBeginSimulationLoad();
    removeAllData();
}

void PlottingWindow::exportData()
{
    nfdchar_t *outPath;

    const nfdresult_t result = NFD_SaveDialog(&outPath, nullptr, 0, nullptr, "plotting.csv");
    if (result == NFD_OKAY)
    {
        if (!m_buffers.empty())
        {
            std::ofstream outputFile;
            outputFile.open(outPath, std::ios::out);

            if (outputFile.is_open())
            {
                outputFile << "time,";
                for (const auto& d : m_buffers.begin()->second.data)
                    outputFile << d.x << ",";
                outputFile << "\n";

				for (auto& it : m_GUIData)
				{
                    if (it && it->isValid())
                    {
                        outputFile << it->getLabel()<< ",";
                        auto buffer = m_buffers[it];
                        for (const auto& d : buffer.data)
                            outputFile << d.y << ",";
                        outputFile << "\n";
                    }
                }
                outputFile.close();
            }
        }
    }
}

models::guidata::GUIData::SPtr PlottingWindow::addData(const std::string& label,
                                                       const std::pair<sofa::core::BaseData*, bool>& data,
                                                       const int& subplotIndex)
{
    size_t index = (subplotIndex >= MAX_NB_PLOT) ? 0: subplotIndex;
    models::guidata::GUIData::SPtr newData = BaseWindow::addData(label,
                                                                 data,
                                                                 std::pair<sofa::core::BaseData*, bool>(nullptr, nullptr),
                                                                 std::pair<sofa::core::BaseData*, bool>(nullptr, nullptr),
                                                                 std::to_string(index),
                                                                 "");
    m_ws_nbRows = ((size_t)m_ws_nbRows < index + 1)? index + 1: m_ws_nbRows;

    return newData;;
}

models::guidata::GUIData::SPtr PlottingWindow::addGUIData(models::guidata::GUIData::SPtr guidata)
{
    models::guidata::GUIData::SPtr newData = BaseWindow::addGUIData(guidata);
    return newData;
}

void PlottingWindow::beforeShowWindow()
{
    auto groot = m_baseGUI->getRootNode().get();

    if(!m_GUIData.empty() && groot->getAnimate())
    {
        for (auto& data: m_GUIData)
        {
            if (data && data->isValid())
            {
                const sofa::defaulttype::AbstractTypeInfo* typeInfo = data->getData()->getValueTypeInfo();
                float value = typeInfo->getScalarValue(data->getData()->getValueVoidPtr(), 0);
                float time = groot->getTime();
                RollingBuffer& buffer = m_buffers[data];
                buffer.addPoint(time, value);
            }
        }
    }
}

void PlottingWindow::registerAndLoadWindowSettings()
{
    registerAndLoadWindowSetting(WS_PLOTTING_NBSUBPLOT, m_ws_nbRows, WindowsSettings::SettingType::LONG);
}

void PlottingWindow::internalShowWindow()
{
    showButtons();
    showPlots();

    // Check drop
    models::guidata::GUIData::SPtr droppedData = getDroppedGUIData();
    if (droppedData && droppedData->isValid())
        changeGUIDataGroup(droppedData, "0");
}

void PlottingWindow::showButtons()
{
    auto positionRight = ImGui::GetCursorPosX() + ImGui::GetWindowSize().x - ImGui::GetFrameHeight() * 3 - ImGui::GetStyle().ItemSpacing.y * 4; // Get position for right buttons
    auto positionMiddle = ImGui::GetCursorPosX() + ImGui::GetWindowSize().x / 2.f; // Get position for middle button

    // Clear button
    if (ImGui::Button("Clear"))
    {
        for(auto& [key, buffer]: m_buffers)
            buffer.clear();
    }

    ImGui::SameLine();

    // Export csv button
    if (!isEnabledByState())
        ImGui::BeginDisabled();

    if (sofaimgui::widgets::Button(ICON_FA_FILE_EXPORT))
    {
        exportData();
    }

    if (!isEnabledByState())
    {
        ImGui::SetItemTooltip("No values to export");
        ImGui::EndDisabled();
    }
    else
    {
        ImGui::SetItemTooltip("Export data");
    }

    ImGui::SameLine();

    char text[] = "Time interval 20 s";
    ImGui::SetCursorPosX(positionMiddle - ImGui::CalcTextSize(text).x / 2.); // Set position to the middle of the header

    ImGui::AlignTextToFramePadding();
    ImGui::Text("%s", text);

    ImGui::SameLine();
    ImGui::SetCursorPosX(positionRight); // Set position to right of the header

    if(sofaimgui::widgets::Button("+##plotting"))
    {
        if (m_ws_nbRows<MAX_NB_PLOT)
            m_ws_nbRows+=1;
    }
    ImGui::SetItemTooltip("Show an additional subplot.");

    ImGui::SameLine();

    if (sofaimgui::widgets::Button("-##plotting"))
    {
        if (m_ws_nbRows>1)
            m_ws_nbRows-=1;
    }
    ImGui::SetItemTooltip("Hide last subplot.");

    ImGui::SameLine();

    bool openOptions = false;
    if (sofaimgui::widgets::Button(ICON_FA_BARS))
        openOptions = true;

    if (openOptions)
    {
        ImGui::OpenPopup("##MyPlotsContext");
    }

    if (ImGui::BeginPopup("##MyPlotsContext"))
    {
        showMenu();
        ImGui::EndPopup();
    }
}

void PlottingWindow::showPlots()
{
    static sofaimgui::models::guidata::GUIData::SPtr dragedData;

    ImGui::PushStyleColor(ImGuiCol_FrameBg, COLOR_TRANSPARENT);

    bool portraitLayout = (ImGui::GetWindowWidth() * 0.75 < ImGui::GetWindowHeight());
    if (ImPlot::BeginSubplots("##myplots",
                              portraitLayout? m_ws_nbRows: m_nbCols,
                              portraitLayout? m_nbCols: m_ws_nbRows,
                              ImVec2(-1, -1),
                              ImPlotSubplotFlags_ShareItems
                              ))
    {
        for (size_t i=0; i< (size_t)m_ws_nbRows*m_nbCols; i++)
        {
            const auto& plots = m_groupedGUIData[std::to_string(i)];
            if (ImPlot::BeginPlot(("##" + std::to_string(i)).c_str(), ImVec2(-1, 0),
                                  ImPlotFlags_NoMouseText | ImPlotFlags_NoMenus))
            {

                ImPlot::SetupLegend(ImPlotLocation_NorthEast, ImPlotLegendFlags_Sort | ImPlotLegendFlags_Outside);
                ImPlot::SetupAxes("Time (s)", nullptr,
                                  ImPlotAxisFlags_AutoFit | ImPlotAxisFlags_NoSideSwitch | ImPlotAxisFlags_NoHighlight,
                                  ImPlotAxisFlags_AutoFit | ImPlotAxisFlags_NoSideSwitch | ImPlotAxisFlags_NoHighlight);

                for (auto& data: plots)
                {
                    if (data && data->isValid())
                    {
                        RollingBuffer& buffer = m_buffers[data];

                        ImPlotSpec spec;
                        spec.Stride = 2 * sizeof(float);
                        std::string dataPath = data->getData()->getPathName();
                        std::string label = data->getLabel() + "##" + dataPath;

                        ImPlot::PlotLine(label.c_str(),
                                         &buffer.data[0].x,
                                         &buffer.data[0].y,
                                         buffer.data.size(),
                                         spec);

                        if (ImGui::IsWindowHovered() && ImGui::GetHoveredID() == ImGui::GetID(label.c_str()))
                            ImGui::SetTooltip("%s", dataPath.c_str());

                        if (ImPlot::BeginDragDropSourceItem(label.c_str())) {
                            dragedData = data;
                            ImGui::SetDragDropPayload("_PLOTTINGSUBDROP", nullptr, 0);
                            ImPlot::ItemIcon(ImPlot::GetLastItemColor());
                            ImGui::SameLine();
                            ImGui::TextUnformatted(data->getLabel().c_str());
                            ImPlot::EndDragDropSource();
                        }
                    }
                }

                if (ImPlot::BeginDragDropTargetPlot())
                {
                    if (ImGui::AcceptDragDropPayload("_PLOTTINGSUBDROP"))
                    {
                        if (dragedData)
                            changeGUIDataGroup(dragedData, std::to_string(i));
                    }
                    ImPlot::EndDragDropTarget();
                }

                ImPlotContext& gp = *GImPlot;
                ImPlotPlot &plot  = *gp.CurrentPlot;
                if (m_subplotPlotIds.size() <= i)
                    m_subplotPlotIds.resize(i + 1);
                m_subplotPlotIds[i] = plot.ID;

                ImPlot::EndPlot();

                ImGui::PushOverrideID(plot.ID);

                if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) &&
                    !plot.Items.Legend.Hovered &&
                    plot.Hovered)
                {
                    ImGui::OpenPopup("##MyPlotContext");
                }

                if (ImGui::BeginPopup("##MyPlotContext"))
                {
                    ImGui::PopStyleColor();
                    showPlotMenu(plot);
                    ImGui::PushStyleColor(ImGuiCol_FrameBg, COLOR_TRANSPARENT);
                    ImGui::EndPopup();
                }

                ImGui::PopID();
            }
        }

        ImPlot::EndSubplots();
    }
    ImGui::PopStyleColor();
}

void PlottingWindow::showMenu()
{
    { // Remove data
        if (ImGui::MenuItem("Remove all data"))
        {
            removeAllData();
        }
    }

    ImGui::Separator();

    { // Plots display options
        bool showMousePosition = ImGui::MenuItem("Show mouse position");
        bool showGrid = ImGui::MenuItem("Show grid");
        bool autofit = ImGui::MenuItem("Auto fit content");
        ImGui::Indent();
        bool autofitX = ImGui::MenuItem("x axis");
        bool autofitY = ImGui::MenuItem("y axis");
        ImGui::Unindent();

        if (showMousePosition || showGrid || autofit || autofitX || autofitY) // User clicked on one menu item
        {
            ImPlotContext& gp = *GImPlot;
            const auto numSubplots = std::min(m_subplotPlotIds.size(),
                                              static_cast<size_t>(m_ws_nbRows * m_nbCols));
            for (size_t i = 0; i < numSubplots; ++i)
            {
                auto* plot = gp.Plots.GetByKey(m_subplotPlotIds[i]);
                if (!plot)
                    continue;

                if (showMousePosition)
                    plot->Flags &= ~ImPlotFlags_NoMouseText;

                if (showGrid)
                {
                    plot->XAxis(0).Flags &= ~ImPlotAxisFlags_NoGridLines;
                    plot->YAxis(0).Flags &= ~ImPlotAxisFlags_NoGridLines;
                }

                if (autofit)
                {
                    plot->XAxis(0).Flags |= ImPlotAxisFlags_AutoFit;
                    plot->YAxis(0).Flags |= ImPlotAxisFlags_AutoFit;
                }

                if (autofitX)
                    plot->XAxis(0).Flags |= ImPlotAxisFlags_AutoFit;

                if (autofitY)
                    plot->YAxis(0).Flags |= ImPlotAxisFlags_AutoFit;
            }
        }
    }
}

void PlottingWindow::showPlotMenu(ImPlotPlot &plot)
{
    ImGui::PushID(plot.ID);

    bool showMousePosition = !ImHasFlag(plot.Flags, ImPlotFlags_NoMouseText);
    if (sofaimgui::widgets::CheckBox("Show mouse position", &showMousePosition))
        ImFlipFlag(plot.Flags, ImPlotFlags_NoMouseText);

    bool showGrid = !ImHasFlag(plot.XAxis(0).Flags, ImPlotAxisFlags_NoGridLines);
    if (sofaimgui::widgets::CheckBox("Show grid", &showGrid))
    {
        ImFlipFlag(plot.XAxis(0).Flags, ImPlotAxisFlags_NoGridLines);
        ImFlipFlag(plot.YAxis(0).Flags, ImPlotAxisFlags_NoGridLines);
    }

    bool autofit = ImHasFlag(plot.XAxis(0).Flags, ImPlotAxisFlags_AutoFit) && ImHasFlag(plot.YAxis(0).Flags, ImPlotAxisFlags_AutoFit);
    if (sofaimgui::widgets::CheckBox("Auto fit content", &autofit))
    {
        if (autofit)
        {
            plot.XAxis(0).Flags |= ImPlotAxisFlags_AutoFit;
            plot.YAxis(0).Flags |= ImPlotAxisFlags_AutoFit;
        } else {
            plot.XAxis(0).Flags &= ~ImPlotAxisFlags_AutoFit;
            plot.YAxis(0).Flags &= ~ImPlotAxisFlags_AutoFit;
        }
    }

    ImGui::Indent();

    bool autofitX = ImHasFlag(plot.XAxis(0).Flags, ImPlotAxisFlags_AutoFit);
    if (sofaimgui::widgets::CheckBox("x axis", &autofitX))
    {
        ImFlipFlag(plot.XAxis(0).Flags, ImPlotAxisFlags_AutoFit);
    }

    bool autofitY = ImHasFlag(plot.YAxis(0).Flags, ImPlotAxisFlags_AutoFit);
    if (sofaimgui::widgets::CheckBox("y axis", &autofitY))
    {
        ImFlipFlag(plot.YAxis(0).Flags, ImPlotAxisFlags_AutoFit);
    }
    ImGui::Unindent();

    ImGui::PopID();
}

void PlottingWindow::removeAllData()
{
    clearGUIData();
    m_buffers.clear();
}

}

