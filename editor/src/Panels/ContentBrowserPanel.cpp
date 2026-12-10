#include "ProjectLight/Editor/Panels/ContentBrowserPanel.h"

#include <algorithm>
#include <cstddef>
#include <imgui.h>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include "ProjectLight/Assets/AssetFileType.h"
#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Core/Ascii.h"
#include "ProjectLight/Editor/Assets/AssetFileOperations.h"

namespace
{
    constexpr char kAssetPathPayloadType[] = "PL_ASSET_PATH";

    enum class EntryAction
    {
        None,
        Rename,
        Move,
        Delete,
        DuplicateScene
    };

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
        for (unsigned char byte : input) {
            bytes.push_back(static_cast<char8_t>(byte));
        }
        return std::filesystem::path{bytes};
    }

    std::optional<std::filesystem::path> PathFromPayload(const ImGuiPayload& payload) {
        if (!payload.Data || payload.DataSize <= 0 || payload.DataSize > 4096)
            return std::nullopt;

        const std::string_view bytes{static_cast<const char*>(payload.Data),
                                     static_cast<std::size_t>(payload.DataSize)};
        if (bytes.find('\0') != std::string_view::npos)
            return std::nullopt;

        try {
            const auto path = PathFromUtf8(bytes);
            if (path.empty() || path.has_root_path() || path.filename().empty())
                return std::nullopt;
            return path;
        } catch (const std::filesystem::filesystem_error&) {
            return std::nullopt;
        }
    }

    void DrawLabeledInput(const char* label, const char* id, char* buffer, std::size_t bufferSize) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(220.0F);
        ImGui::InputText(id, buffer, bufferSize);
    }

    const char* AssetErrorAdvice(const std::error_code& error) {
        if (error == std::errc::permission_denied) {
            return "Check permissions and keep the path inside Assets.";
        }
        if (error == std::errc::no_such_file_or_directory) {
            return "Refresh the browser; the item or destination may have moved.";
        }
        if (error == std::errc::invalid_argument) {
            return "Use a valid name or path inside Assets.";
        }
        if (error == std::errc::file_exists) {
            return "Choose a different name or destination.";
        }
        if (error == std::errc::not_a_directory) {
            return "Choose an existing folder as the destination.";
        }
        return "Check the path and try again.";
    }
}

namespace ProjectLight
{
    ContentBrowserPanel::ContentBrowserPanel(const ProjectPaths& projectPaths)
        : m_ProjectPaths(projectPaths) {}

    void ContentBrowserPanel::OnImGuiRender() {
        if (ImGui::Begin("Content Browser")) {
            const bool atRoot = m_CurrentRelativeDirectory.empty();
            const auto upDirectory = m_CurrentRelativeDirectory.parent_path();

            ImGui::BeginDisabled(atRoot);
            if (ImGui::Button("Up")) {
                if (NavigateUp()) {
                    m_SearchText[0] = '\0';
                }
            }
            if (!atRoot && ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload =
                        ImGui::AcceptDragDropPayload(kAssetPathPayloadType);
                    payload && payload->IsDelivery()) {
                    if (const auto source = PathFromPayload(*payload)) {
                        m_InlineOperationError =
                            MoveAssetEntry(m_ProjectPaths, *source, upDirectory);
                        if (!m_InlineOperationError) {
                            m_SearchDirty = true;
                        }
                    } else {
                        m_InlineOperationError = std::make_error_code(std::errc::invalid_argument);
                    }
                }
                ImGui::EndDragDropTarget();
            }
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

            ImGui::SetNextItemWidth(-90.0F);
            const bool queryChanged = ImGui::InputTextWithHint(
                "##SearchAssets", "Search assets...", m_SearchText.data(), m_SearchText.size());

            ImGui::SameLine();
            ImGui::BeginDisabled(m_SearchText[0] == '\0');
            const bool refreshRequested = ImGui::Button("Refresh");
            ImGui::EndDisabled();

            if (m_SearchText[0] != '\0' && (queryChanged || refreshRequested || m_SearchDirty)) {
                m_SearchResults = SearchAssets(m_SearchText.data());
            }
            m_SearchDirty = false;

            if (ImGui::BeginPopupModal("Create Folder", nullptr,
                                       ImGuiWindowFlags_AlwaysAutoResize)) {
                DrawLabeledInput("name:", "##FolderName", m_OperationDialog.Input.data(),
                                 m_OperationDialog.Input.size());

                if (ImGui::Button("Create")) {
                    m_OperationDialog.Error =
                        CreateAssetDirectory(m_ProjectPaths, m_CurrentRelativeDirectory,
                                             PathFromUtf8(m_OperationDialog.Input.data()));
                    if (!m_OperationDialog.Error) {
                        m_SearchDirty = true;
                        ImGui::CloseCurrentPopup();
                    }
                }

                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    ImGui::CloseCurrentPopup();

                if (m_OperationDialog.Error) {
                    ImGui::TextWrapped("Could not create folder: %s\n%s",
                                       m_OperationDialog.Error.message().c_str(),
                                       AssetErrorAdvice(m_OperationDialog.Error));
                }

                ImGui::EndPopup();
            }

            ImGui::Separator();

            if (m_InlineOperationError) {
                ImGui::TextWrapped("File operation failed: %s\n%s",
                                   m_InlineOperationError.message().c_str(),
                                   AssetErrorAdvice(m_InlineOperationError));
            }

            const bool searching = m_SearchText[0] != '\0';
            const ContentBrowserListing currentListing =
                searching ? ContentBrowserListing{} : ListCurrentDirectory();
            const ContentBrowserListing& listing = searching ? m_SearchResults : currentListing;
            if (listing.Error) {
                ImGui::TextWrapped(
                    searching ? "Could not search assets: %s\n%s" : "Could not read folder: %s\n%s",
                    listing.Error.message().c_str(), AssetErrorAdvice(listing.Error));
            } else if (listing.Entries.empty()) {
                ImGui::TextDisabled(searching ? "No matching assets." : "This folder is empty.");
            } else {
                for (const ContentBrowserEntry& entry : listing.Entries) {
                    const auto utf8Name = entry.RelativePath.filename().u8string();
                    const std::string name{utf8Name.begin(), utf8Name.end()};
                    const auto utf8Path = entry.RelativePath.generic_u8string();
                    const std::string pathText{utf8Path.begin(), utf8Path.end()};
                    const std::string& label = searching ? pathText : name;

                    ImGui::PushID(pathText.c_str());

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
                                     ImGui::GetColorU32(ImGuiCol_Text), label.c_str());

                    std::optional<std::filesystem::path> droppedSource;
                    if (entry.IsDirectory && ImGui::BeginDragDropTarget()) {
                        if (const ImGuiPayload* payload =
                                ImGui::AcceptDragDropPayload(kAssetPathPayloadType);
                            payload && payload->IsDelivery()) {
                            droppedSource = PathFromPayload(*payload);
                            if (!droppedSource)
                                m_InlineOperationError =
                                    std::make_error_code(std::errc::invalid_argument);
                        }
                        ImGui::EndDragDropTarget();
                    }

                    EntryAction requestedAction = EntryAction::None;
                    if (ImGui::BeginPopupContextItem()) {
                        if (ImGui::MenuItem("Rename")) {
                            requestedAction = EntryAction::Rename;
                        }
                        if (ImGui::MenuItem("Move")) {
                            requestedAction = EntryAction::Move;
                        }
                        if (!entry.IsDirectory && entry.RelativePath.extension() == ".plscene") {
                            if (ImGui::MenuItem("Duplicate Scene")) {
                                requestedAction = EntryAction::DuplicateScene;
                            }
                        }
                        if (ImGui::MenuItem("Delete")) {
                            requestedAction = EntryAction::Delete;
                        }
                        ImGui::EndPopup();
                    }

                    if (ImGui::BeginDragDropSource()) {
                        const auto pathBytes = entry.RelativePath.generic_u8string();
                        ImGui::SetDragDropPayload(kAssetPathPayloadType, pathBytes.data(),
                                                  pathBytes.size());
                        ImGui::TextUnformatted(name.c_str());
                        ImGui::EndDragDropSource();
                    }
                    ImGui::PopID();

                    if (requestedAction == EntryAction::Rename) {
                        m_OperationDialog = {};
                        m_OperationDialog.Source = entry.RelativePath;

                        if (name.size() >= m_OperationDialog.Input.size())
                            m_OperationDialog.Error =
                                std::make_error_code(std::errc::filename_too_long);
                        else
                            std::copy(name.begin(), name.end(), m_OperationDialog.Input.begin());

                        ImGui::OpenPopup("Rename Entry");
                    }
                    if (requestedAction == EntryAction::Move) {
                        m_OperationDialog = {};
                        m_OperationDialog.Source = entry.RelativePath;
                        ImGui::OpenPopup("Move Entry");
                    }
                    if (requestedAction == EntryAction::DuplicateScene) {
                        m_OperationDialog = {};
                        m_OperationDialog.Source = entry.RelativePath;

                        const auto utf8Stem = entry.RelativePath.stem().u8string();
                        std::string proposedName{utf8Stem.begin(), utf8Stem.end()};
                        proposedName += " Copy.plscene";

                        if (proposedName.size() >= m_OperationDialog.Input.size()) {
                            m_OperationDialog.Error =
                                std::make_error_code(std::errc::filename_too_long);
                        } else {
                            std::copy(proposedName.begin(), proposedName.end(),
                                      m_OperationDialog.Input.begin());
                        }

                        ImGui::OpenPopup("Duplicate Scene");
                    }

                    if (requestedAction == EntryAction::Delete) {
                        m_InlineOperationError =
                            DeleteAssetEntry(m_ProjectPaths, entry.RelativePath);
                        if (!m_InlineOperationError) {
                            m_SearchDirty = true;
                            break;
                        }
                    }

                    if (droppedSource) {
                        m_InlineOperationError =
                            MoveAssetEntry(m_ProjectPaths, *droppedSource, entry.RelativePath);
                        if (!m_InlineOperationError) {
                            m_SearchDirty = true;
                            break;
                        }
                    }

                    if (clicked && entry.IsDirectory &&
                        ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                        if (NavigateTo(entry.RelativePath)) {
                            m_SearchText[0] = '\0';
                        }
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
                if (!m_OperationDialog.Error) {
                    m_SearchDirty = true;
                    ImGui::CloseCurrentPopup();
                }
            }

            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
                ImGui::CloseCurrentPopup();

            if (m_OperationDialog.Error) {
                ImGui::TextWrapped("Could not rename: %s\n%s",
                                   m_OperationDialog.Error.message().c_str(),
                                   AssetErrorAdvice(m_OperationDialog.Error));
            }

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
                if (!m_OperationDialog.Error) {
                    m_SearchDirty = true;
                    ImGui::CloseCurrentPopup();
                }
            }

            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
                ImGui::CloseCurrentPopup();

            if (m_OperationDialog.Error) {
                ImGui::TextWrapped("Could not move: %s\n%s",
                                   m_OperationDialog.Error.message().c_str(),
                                   AssetErrorAdvice(m_OperationDialog.Error));
            }
            ImGui::EndPopup();
        }

        if (ImGui::BeginPopupModal("Duplicate Scene", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Copies the saved file; unsaved edits are not included.");
            DrawLabeledInput("name:", "##DuplicateSceneName", m_OperationDialog.Input.data(),
                             m_OperationDialog.Input.size());
            ImGui::TextDisabled("Name must end in .plscene.");

            if (ImGui::Button("Duplicate")) {
                m_OperationDialog.Error =
                    DuplicateSceneFile(m_ProjectPaths, m_OperationDialog.Source,
                                       PathFromUtf8(m_OperationDialog.Input.data()));
                if (!m_OperationDialog.Error) {
                    m_SearchDirty = true;
                    ImGui::CloseCurrentPopup();
                }
            }

            ImGui::SameLine();
            if (ImGui::Button("Cancel")) {
                ImGui::CloseCurrentPopup();
            }

            if (m_OperationDialog.Error) {
                ImGui::TextWrapped("Could not duplicate scene: %s\n%s",
                                   m_OperationDialog.Error.message().c_str(),
                                   AssetErrorAdvice(m_OperationDialog.Error));
            }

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

    ContentBrowserListing ContentBrowserPanel::SearchAssets(std::string_view query) const {
        namespace fs = std::filesystem;

        if (query.empty()) {
            return ListCurrentDirectory();
        }

        ContentBrowserListing results;
        std::string foldedQuery{query};
        FoldAsciiInPlace(foldedQuery);

        try {
            const fs::path& assetRoot = m_ProjectPaths.GetAssetRoot();
            for (const auto& entry : fs::recursive_directory_iterator{assetRoot}) {
                const fs::path relativePath = entry.path().lexically_relative(assetRoot);
                const auto utf8Path = relativePath.generic_u8string();
                std::string pathText{utf8Path.begin(), utf8Path.end()};

                FoldAsciiInPlace(pathText);
                if (pathText.find(foldedQuery) == std::string::npos) {
                    continue;
                }

                results.Entries.push_back({relativePath, entry.is_directory()});
            }
        } catch (const fs::filesystem_error& error) {
            results.Entries.clear();
            results.Error = error.code();
            return results;
        }

        std::sort(results.Entries.begin(), results.Entries.end(),
                  [](const ContentBrowserEntry& left, const ContentBrowserEntry& right) {
                      if (left.IsDirectory != right.IsDirectory) {
                          return left.IsDirectory;
                      }
                      return left.RelativePath < right.RelativePath;
                  });
        return results;
    }
}
