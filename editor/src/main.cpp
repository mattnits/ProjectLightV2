#include <exception>
#include <filesystem>
#include <iostream>
#include <utility>

#include "ProjectLight/Assets/ProjectPath.h"
#include "ProjectLight/Core/Engine.h"
#include "ProjectLight/Editor/Assets/EditorScenePaths.h"
#include "ProjectLight/Editor/EditorApplication.h"
#include "ProjectLight/Window/Window.h"

int main() {

    try {
        const std::filesystem::path projectRoot{PROJECTLIGHT_EDITOR_DEFAULT_PROJECT_DIR};
        const std::filesystem::path assetRoot = projectRoot / "Assets";
        std::filesystem::create_directories(assetRoot /
                                            ProjectLight::EditorScenePaths::ScenesDirectory);
        ProjectLight::ProjectPaths paths{projectRoot, "Assets"};

        ProjectLight::WindowSpecification windowSpecification;
        windowSpecification.Title = "ProjectLight Editor";
        windowSpecification.Width = 1600;
        windowSpecification.Height = 900;
        windowSpecification.VSync = true;

        ProjectLight::Engine engine{windowSpecification};
        ProjectLight::EditorApplication editor{engine, std::move(paths)};
        engine.Run(editor);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Could not start editor: " << error.what() << '\n';
        return 1;
    }
}
