#include "ProjectLight/Editor/Panels/ContentBrowserPanel.h"

#include <algorithm>
#include <cstddef>
#include <imgui.h>
#include <string>
#include <string_view>

#include "ProjectLight/Assets/AssetFileType.h"
#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Editor/Assets/AssetFileOperations.h"

namespace
{
    void DrawEntryIcon(ImDrawList& drawList, ImVec2 position, float size, bool isDirectory,
                       ProjectLight::AssetFileType fileType) {
        const float x = position.x;
        const float y = position.y;

        if (isDirectory) {
            constexpr ImU32 color = IM_COL32(231, 177, 76, 255);
            drawList.AddRectFilled({x, y + size * 0.30F}, {x + size, y + size * 0.90F}, color,
                                   size * 0.10F);
            drawList.AddRectFilled({x + size * 0.08F, y + size * 0.14F},
                                   {x + size * 0.48F, y + size * 0.38F}, color);
        } else {
            ImU32 color = IM_COL32(169, 193, 214, 255); // Unknown
            switch (fileType) {
            case ProjectLight::AssetFileType::Image:
                color = IM_COL32(93, 195, 190, 255);
                break;
            case ProjectLight::AssetFileType::Model:
                color = IM_COL32(181, 145, 222, 255);
                break;
            case ProjectLight::AssetFileType::Shader:
                color = IM_COL32(144, 204, 123, 255);
                break;
            case ProjectLight::AssetFileType::Unknown:
                break;
            }
            constexpr ImU32 detail = IM_COL32(49, 67, 84, 255);
            drawList.AddRectFilled({x + size * 0.14F, y + size * 0.05F},
                                   {x + size * 0.86F, y + size * 0.95F}, color);
            drawList.AddLine({x + size * 0.28F, y + size * 0.48F},
                             {x + size * 0.72F, y + size * 0.48F}, detail);
            drawList.AddLine({x + size * 0.28F, y + size * 0.65F},
                             {x + size * 0.72F, y + size * 0.65F}, detail);
        }
    }

    std::filesystem::path PathFromUtf8(std::string_view input) {
        std::u8string bytes;
        bytes.reserve(input.size());
        for (unsigned char byte : input)
            bytes.push_back(static_cast<char8_t>(byte));
        return std::filesystem::path{bytes};
    }

    void DrawLabeledInput(const char* label, const char* id, char* buffer, std::size_t bufferSize) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220.0F);
        ImGui::InputText(id, buffer, bufferSize);
    }
}

namespace ProjectLight
{
    ContentBrowserPanel::ContentBrowserPanel(const ProjectPaths& projectPaths)
        : m_ProjectPaths(projectPaths) {}

    void ContentBrowserPanel::OnImGuiRender() {
        if (ImGui::Begin("Content Browser")) {
            const bool atRoot = m_CurrentRelativeDirectory.empty();

            ImGui::BeginDisabled(atRoot);
            if (ImGui::Button("Up"))
                static_cast<void>(NavigateUp());
            ImGui::EndDisabled();

            ImGui::SameLine();
            if (ImGui::Button("New Folder")) {
                m_OperationDialog = {};
                ImGui::OpenPopup("Create Folder");
            }

            ImGui::SameLine();
            std::string location = "Assets";
            if (!atRoot)
                location += "/" + m_CurrentRelativeDirectory.generic_string();
            ImGui::TextUnformatted(location.c_str());

            if (ImGui::BeginPopupModal("Create Folder", nullptr,
                                       ImGuiWindowFlags_AlwaysAutoResize)) {
                DrawLabeledInput("name:", "##FolderName", m_OperationDialog.Input.data(),
                                 m_OperationDialog.Input.size());

                if (ImGui::Button("Create")) {
                    m_OperationDialog.Error =
                        CreateAssetDirectory(m_ProjectPaths, m_CurrentRelativeDirectory,
                                             PathFromUtf8(m_OperationDialog.Input.data()));
                    if (!m_OperationDialog.Error)
                        ImGui::CloseCurrentPopup();
                }

                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();

                if (m_OperationDialog.Error)
                    ImGui::TextWrapped("Could not create folder: %s",
                                       m_OperationDialog.Error.message().c_str());

                ImGui::EndPopup();
            }

            ImGui::Separator();

            if (m_InlineOperationError)
                ImGui::TextWrapped("Could not delete: %s",
                                   m_InlineOperationError.message().c_str());

            const ContentBrowserListing listing = ListCurrentDirectory();
            if (listing.Error) {
                ImGui::TextWrapped("Could not read folder: %s", listing.Error.message().c_str());
            } else if (listing.Entries.empty()) {
                ImGui::TextDisabled("This folder is empty.");
            } else {
                for (const ContentBrowserEntry& entry : listing.Entries) {
                    const auto utf8Name = entry.RelativePath.filename().u8string();
                    const std::string name{utf8Name.begin(), utf8Name.end()};

                    ImGui::PushID(name.c_str());
                    const bool clicked =
                        ImGui::Selectable("##entry", false, ImGuiSelectableFlags_AllowDoubleClick,
                                          {0.0F, ImGui::GetFrameHeight()});

                    const ImVec2 rowMin = ImGui::GetItemRectMin();
                    const ImVec2 rowMax = ImGui::GetItemRectMax();
                    const float iconSize = ImGui::GetTextLineHeight();
                    const float textY = rowMin.y + (rowMax.y - rowMin.y - iconSize) * 0.5F;
                    ImDrawList& drawList = *ImGui::GetWindowDrawList();

                    DrawEntryIcon(drawList, {rowMin.x + 4.0F, textY}, iconSize, entry.IsDirectory,
                                  ClassifyAssetFile(entry.RelativePath));
                    drawList.AddText({rowMin.x + iconSize + 10.0F, textY},
                                     ImGui::GetColorU32(ImGuiCol_Text), name.c_str());

                    bool renameRequested = false;
                    bool deleteRequested = false;
                    bool moveRequested = false;
                    if (ImGui::BeginPopupContextItem()) {
                        renameRequested = ImGui::MenuItem("Rename");
                        moveRequested = ImGui::MenuItem("Move");
                        deleteRequested = ImGui::MenuItem("Delete");
                        ImGui::EndPopup();
                    }
                    ImGui::PopID();

                    if (renameRequested) {
                        m_OperationDialog = {};
                        m_OperationDialog.Source = entry.RelativePath;

                        if (name.size() >= m_OperationDialog.Input.size())
                            m_OperationDialog.Error =
                                std::make_error_code(std::errc::filename_too_long);
                        else
                            std::copy(name.begin(), name.end(), m_OperationDialog.Input.begin());

                        ImGui::OpenPopup("Rename Entry");
                    }
                    if (moveRequested) {
                        m_OperationDialog = {};
                        m_OperationDialog.Source = entry.RelativePath;
                        ImGui::OpenPopup("Move Entry");
                    }
                    if (deleteRequested) {
                        m_InlineOperationError =
                            DeleteAssetEntry(m_ProjectPaths, entry.RelativePath);
                        if (!m_InlineOperationError)
                            break;
                    }

                    if (clicked && entry.IsDirectory &&
                        ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                        static_cast<void>(NavigateTo(entry.RelativePath));
                        break;
                    }
                }
            }
        }

        if (ImGui::BeginPopupModal("Rename Entry", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            DrawLabeledInput("name:", "##RenameName", m_OperationDialog.Input.data(),
                             m_OperationDialog.Input.size());

            if (ImGui::Button("Rename")) {
                m_OperationDialog.Error =
                    RenameAssetEntry(m_ProjectPaths, m_OperationDialog.Source,
                                     PathFromUtf8(m_OperationDialog.Input.data()));
                if (!m_OperationDialog.Error)
                    ImGui::CloseCurrentPopup();
            }

            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
                ImGui::CloseCurrentPopup();

            if (m_OperationDialog.Error)
                ImGui::TextWrapped("Could not rename: %s",
                                   m_OperationDialog.Error.message().c_str());

            ImGui::EndPopup();
        }

        if (ImGui::BeginPopupModal("Move Entry", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Folder relative to Assets; leave empty for the root.");
            DrawLabeledInput("destination:", "##MoveDestination", m_OperationDialog.Input.data(),
                             m_OperationDialog.Input.size());

            if (ImGui::Button("Move")) {
                m_OperationDialog.Error =
                    MoveAssetEntry(m_ProjectPaths, m_OperationDialog.Source,
                                   PathFromUtf8(m_OperationDialog.Input.data()));
                if (!m_OperationDialog.Error)
                    ImGui::CloseCurrentPopup();
            }

            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
                ImGui::CloseCurrentPopup();

            if (m_OperationDialog.Error)
                ImGui::TextWrapped("Could not move: %s", m_OperationDialog.Error.message().c_str());

            ImGui::EndPopup();
        }
        ImGui::End();
    }

    const std::filesystem::path& ContentBrowserPanel::GetCurrentRelativeDirectory() const noexcept {
        return m_CurrentRelativeDirectory;
    }

    bool ContentBrowserPanel::NavigateTo(const std::filesystem::path& relativeDirectory) {
        namespace fs = std::filesystem;

        const auto resolved = m_ProjectPaths.ResolveAssetPath(relativeDirectory);
        if (!resolved || !fs::is_directory(*resolved))
            return false;

        const auto& assetRoot = m_ProjectPaths.GetAssetRoot();
        m_CurrentRelativeDirectory =
            (*resolved == assetRoot) ? fs::path{} : resolved->lexically_relative(assetRoot);
        return true;
    }

    bool ContentBrowserPanel::NavigateUp() {
        if (m_CurrentRelativeDirectory.empty())
            return false;

        return NavigateTo(m_CurrentRelativeDirectory.parent_path());
    }

    ContentBrowserListing ContentBrowserPanel::ListCurrentDirectory() const {
        namespace fs = std::filesystem;
        ContentBrowserListing listing;

        try {
            const auto directory = m_ProjectPaths.ResolveAssetPath(m_CurrentRelativeDirectory);
            if (!directory) {
                listing.Error = std::make_error_code(std::errc::permission_denied);
                return listing;
            }

            const auto& assetRoot = m_ProjectPaths.GetAssetRoot();
            for (const auto& entry : fs::directory_iterator{*directory}) {
                listing.Entries.push_back(
                    {entry.path().lexically_relative(assetRoot), entry.is_directory()});
            }
        } catch (const fs::filesystem_error& error) {
            listing.Entries.clear();
            listing.Error = error.code();
            return listing;
        }

        std::sort(listing.Entries.begin(), listing.Entries.end(),
                  [](const ContentBrowserEntry& left, const ContentBrowserEntry& right) {
                      if (left.IsDirectory != right.IsDirectory)
                          return left.IsDirectory;
                      return left.RelativePath.filename() < right.RelativePath.filename();
                  });

        return listing;
    }
}
