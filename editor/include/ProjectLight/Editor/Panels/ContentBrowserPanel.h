#pragma once

#include <array>
#include <filesystem>
#include <system_error>
#include <vector>

namespace ProjectLight
{
    class ProjectPaths;

    struct ContentBrowserEntry
    {
        std::filesystem::path RelativePath;
        bool IsDirectory = false;
    };

    struct ContentBrowserListing
    {
        std::vector<ContentBrowserEntry> Entries;
        std::error_code Error;
    };

    class ContentBrowserPanel
    {
    public:
        explicit ContentBrowserPanel(const ProjectPaths& projectPaths);

        void OnImGuiRender();

        [[nodiscard]] const std::filesystem::path& GetCurrentRelativeDirectory() const noexcept;
        [[nodiscard]] bool NavigateTo(const std::filesystem::path& relativeDirectory);
        [[nodiscard]] bool NavigateUp();
        [[nodiscard]] ContentBrowserListing ListCurrentDirectory() const;

    private:
        struct OperationDialogState
        {
            std::filesystem::path Source;
            std::array<char, 1024> Input{};
            std::error_code Error;
        };

        const ProjectPaths& m_ProjectPaths;
        std::filesystem::path m_CurrentRelativeDirectory;

        OperationDialogState m_OperationDialog;
        std::error_code m_InlineOperationError;
    };
}
