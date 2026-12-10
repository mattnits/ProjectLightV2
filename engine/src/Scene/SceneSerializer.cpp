#include "ProjectLight/Scene/SceneSerializer.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <glm/vec3.hpp>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "ProjectLight/Core/UUID.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"

namespace
{
    struct ParsedEntityRecord
    {
        ProjectLight::UUID ID;
        std::string Name;
        std::optional<ProjectLight::UUID> ParentID;
        ProjectLight::TransformComponent Transform;
        std::optional<ProjectLight::MeshRendererComponent> MeshRenderer;
    };

    constexpr int kCurrentSceneVersion = 1;

    nlohmann::json SerializeTransform(ProjectLight::UUID id,
                                      const ProjectLight::TransformComponent& transform) {
        const auto allFinite = [](const glm::vec3& value) {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        };

        if (!allFinite(transform.Translation)) {
            throw std::invalid_argument{"entity " + std::to_string(id.GetValue()) +
                                        " transform.translation contains a non-finite value"};
        }
        if (!allFinite(transform.Rotation)) {
            throw std::invalid_argument{"entity " + std::to_string(id.GetValue()) +
                                        " transform.rotationDegrees contains a non-finite value"};
        }
        if (!allFinite(transform.Scale)) {
            throw std::invalid_argument{"entity " + std::to_string(id.GetValue()) +
                                        " transform.scale contains a non-finite value"};
        }
        return {
            {"translation",
             {transform.Translation.x, transform.Translation.y, transform.Translation.z}},
            {"rotationDegrees", {transform.Rotation.x, transform.Rotation.y, transform.Rotation.z}},
            {"scale", {transform.Scale.x, transform.Scale.y, transform.Scale.z}}};
    }

    nlohmann::json SerializeEntity(ProjectLight::UUID id, const std::string& name,
                                   const ProjectLight::TransformComponent& transform,
                                   std::optional<ProjectLight::UUID> parentId,
                                   const ProjectLight::MeshRendererComponent* meshRenderer) {
        nlohmann::json entity{{"id", std::to_string(id.GetValue())},
                              {"name", name},
                              {"parent", nullptr},
                              {"transform", SerializeTransform(id, transform)}};

        if (parentId.has_value()) {
            entity["parent"] = std::to_string(parentId->GetValue());
        }

        if (meshRenderer != nullptr) {
            if (!meshRenderer->MeshAsset.IsValid()) {
                throw std::invalid_argument{"entity " + std::to_string(id.GetValue()) +
                                            " meshRenderer.meshAsset is invalid"};
            }

            entity["meshRenderer"] = {
                {"meshAsset", std::to_string(meshRenderer->MeshAsset.GetValue())},
                {"visible", meshRenderer->IsVisible}};
        }

        return entity;
    }

    nlohmann::json SerializeScene(const ProjectLight::Scene& scene) {
        using Record = std::pair<std::uint64_t, nlohmann::json>;
        std::vector<Record> records;

        scene.ForEachEntityData([&](ProjectLight::UUID id, const std::string& name,
                                    const ProjectLight::TransformComponent& transform,
                                    std::optional<ProjectLight::UUID> parentId,
                                    const ProjectLight::MeshRendererComponent* meshRenderer) {
            records.emplace_back(id.GetValue(),
                                 SerializeEntity(id, name, transform, parentId, meshRenderer));
        });

        std::sort(records.begin(), records.end(),
                  [](const Record& left, const Record& right) { return left.first < right.first; });

        nlohmann::json entities = nlohmann::json::array();
        for (auto& record : records) {
            entities.push_back(std::move(record.second));
        }

        return {{"version", kCurrentSceneVersion}, {"entities", std::move(entities)}};
    }

    std::optional<ProjectLight::UUID> ParseUUID(const nlohmann::json& value) {
        if (!value.is_string()) {
            return std::nullopt;
        }

        const std::string& text = value.get_ref<const std::string&>();
        std::uint64_t number = 0;
        const char* end = text.data() + text.size();
        const auto result = std::from_chars(text.data(), end, number);

        if (result.ec != std::errc{} || result.ptr != end || number == 0) {
            return std::nullopt;
        }

        return ProjectLight::UUID{number};
    }

    std::optional<ProjectLight::AssetHandle> ParseAssetHandle(const nlohmann::json& value) {
        const auto id = ParseUUID(value);
        if (!id) {
            return std::nullopt;
        }

        return ProjectLight::AssetHandle{id->GetValue()};
    }

    std::optional<ProjectLight::MeshRendererComponent>
    ParseMeshRenderer(const nlohmann::json& value, std::string& reason) {
        if (!value.is_object()) {
            reason = "has invalid meshRenderer (expected an object)";
            return std::nullopt;
        }

        const auto meshAssetValue = value.find("meshAsset");
        const auto visibleValue = value.find("visible");

        if (meshAssetValue == value.end()) {
            reason = "is missing meshRenderer.meshAsset";
            return std::nullopt;
        }
        if (visibleValue == value.end()) {
            reason = "is missing meshRenderer.visible";
            return std::nullopt;
        }
        if (value.size() != 2) {
            reason = "has an unsupported meshRenderer field";
            return std::nullopt;
        }

        const auto meshAsset = ParseAssetHandle(*meshAssetValue);
        if (!meshAsset) {
            reason = "has invalid meshRenderer.meshAsset (expected a nonzero decimal string)";
            return std::nullopt;
        }
        if (!visibleValue->is_boolean()) {
            reason = "has invalid meshRenderer.visible (expected a boolean)";
            return std::nullopt;
        }

        ProjectLight::MeshRendererComponent renderer;
        renderer.MeshAsset = *meshAsset;
        renderer.IsVisible = visibleValue->get<bool>();
        return renderer;
    }

    std::optional<glm::vec3> ParseVec3(const nlohmann::json& value) {
        if (!value.is_array() || value.size() != 3) {
            return std::nullopt;
        }

        glm::vec3 result{0.0F};
        for (int index = 0; index < 3; ++index) {
            const auto& component = value.at(index);
            if (!component.is_number()) {
                return std::nullopt;
            }

            const float number = component.get<float>();
            if (!std::isfinite(number)) {
                return std::nullopt;
            }
            result[index] = number;
        }

        return result;
    }

    std::optional<ProjectLight::TransformComponent> ParseTransform(const nlohmann::json& value,
                                                                   std::string& reason) {
        if (!value.is_object()) {
            reason = "has invalid transform (expected an object)";
            return std::nullopt;
        }
        const auto translationValue = value.find("translation");
        const auto rotationValue = value.find("rotationDegrees");
        const auto scaleValue = value.find("scale");

        if (translationValue == value.end()) {
            reason = "is missing transform.translation";
            return std::nullopt;
        }
        if (rotationValue == value.end()) {
            reason = "is missing transform.rotationDegrees";
            return std::nullopt;
        }
        if (scaleValue == value.end()) {
            reason = "is missing transform.scale";
            return std::nullopt;
        }
        if (value.size() != 3) {
            reason = "has an unsupported transform field";
            return std::nullopt;
        }

        const auto translation = ParseVec3(*translationValue);
        if (!translation) {
            reason = "has invalid transform.translation (expected three finite numbers)";
            return std::nullopt;
        }
        const auto rotation = ParseVec3(*rotationValue);
        if (!rotation) {
            reason = "has invalid transform.rotationDegrees (expected three finite numbers)";
            return std::nullopt;
        }
        const auto scale = ParseVec3(*scaleValue);
        if (!scale) {
            reason = "has invalid transform.scale (expected three finite numbers)";
            return std::nullopt;
        }

        return ProjectLight::TransformComponent{*translation, *rotation, *scale};
    }

    std::optional<ParsedEntityRecord> ParseEntityRecord(const nlohmann::json& entity,
                                                        std::string& reason) {
        if (!entity.is_object()) {
            reason = "must be an object";
            return std::nullopt;
        }

        const auto idValue = entity.find("id");
        const auto nameValue = entity.find("name");
        const auto parentValue = entity.find("parent");
        const auto transformValue = entity.find("transform");
        if (idValue == entity.end()) {
            reason = "is missing id";
            return std::nullopt;
        }
        if (nameValue == entity.end()) {
            reason = "is missing name";
            return std::nullopt;
        }
        if (!nameValue->is_string()) {
            reason = "has invalid name (expected a string)";
            return std::nullopt;
        }
        if (parentValue == entity.end()) {
            reason = "is missing parent";
            return std::nullopt;
        }
        if (transformValue == entity.end()) {
            reason = "is missing transform";
            return std::nullopt;
        }

        const auto id = ParseUUID(*idValue);
        if (!id) {
            reason = "has an invalid id";
            return std::nullopt;
        }
        const auto transform = ParseTransform(*transformValue, reason);
        if (!transform) {
            return std::nullopt;
        }

        std::optional<ProjectLight::UUID> parentId;
        if (!parentValue->is_null()) {
            parentId = ParseUUID(*parentValue);
            if (!parentId) {
                reason = "has invalid parent (expected an entity ID or null)";
                return std::nullopt;
            }
            if (*parentId == *id) {
                reason = "cannot be its own parent";
                return std::nullopt;
            }
        }

        std::optional<ProjectLight::MeshRendererComponent> meshRenderer;
        const auto rendererValue = entity.find("meshRenderer");
        if (rendererValue != entity.end()) {
            meshRenderer = ParseMeshRenderer(*rendererValue, reason);
            if (!meshRenderer) {
                return std::nullopt;
            }
        }
        if (entity.size() != (meshRenderer ? 5U : 4U)) {
            reason = "has an unsupported entity field";
            return std::nullopt;
        }
        return ParsedEntityRecord{*id, nameValue->get<std::string>(), parentId, *transform,
                                  meshRenderer};
    }
}

namespace ProjectLight
{
    bool SceneSerializer::Save(const Scene& scene, const std::filesystem::path& filePath,
                               std::string& error) {
        error.clear();

        std::string contents;
        try {
            contents = SerializeScene(scene).dump(2);
            contents.push_back('\n');
        } catch (const std::exception& exception) {
            error = "Could not save scene '" + filePath.string() + "': " + exception.what();
            return false;
        }

        namespace fs = std::filesystem;

        fs::path temporaryPath = filePath;
        temporaryPath += "." + std::to_string(UUID{}.GetValue()) + ".tmp";

        std::ofstream output{temporaryPath, std::ios::binary | std::ios::trunc};
        if (!output) {
            error = "Could not open temporary scene file: " + temporaryPath.string();
            return false;
        }

        output << contents;
        output.close();
        if (!output) {
            std::error_code cleanupError;
            fs::remove(temporaryPath, cleanupError);
            error = "Could not write temporary scene file: " + temporaryPath.string();
            return false;
        }

        std::error_code renameError;
        fs::rename(temporaryPath, filePath, renameError);
        if (renameError) {
            std::error_code cleanupError;
            fs::remove(temporaryPath, cleanupError);
            error = "Could not replace scene file '" + filePath.string() +
                    "': " + renameError.message();
            return false;
        }

        return true;
    }

    std::unique_ptr<Scene> SceneSerializer::Load(const std::filesystem::path& filePath,
                                                 std::string& error) {
        error.clear();

        std::ifstream input{filePath, std::ios::binary};
        if (!input) {
            error = "Could not open scene file: " + filePath.string();
            return nullptr;
        }
        const std::string fileContext = "Scene '" + filePath.string() + "': ";

        try {
            const nlohmann::json document = nlohmann::json::parse(input);
            if (!document.is_object()) {
                error = fileContext + "root must be an object";
                return nullptr;
            }

            const auto version = document.find("version");
            if (version == document.end() || !version->is_number_integer()) {
                error = fileContext + "invalid scene version";
                return nullptr;
            }
            if (*version != kCurrentSceneVersion) {
                error = fileContext + "unsupported scene version " + version->dump() +
                        " (supported version: " + std::to_string(kCurrentSceneVersion) + ")";
                return nullptr;
            }

            const auto entities = document.find("entities");
            if (entities == document.end()) {
                error = fileContext + "is missing entities";
                return nullptr;
            }
            if (!entities->is_array()) {
                error = fileContext + "entities must be an array";
                return nullptr;
            }
            if (document.size() != 2) {
                error = fileContext + "has an unsupported root field";
                return nullptr;
            }

            auto loaded = std::make_unique<Scene>();
            std::vector<ParsedEntityRecord> records;
            records.reserve(entities->size());

            for (std::size_t index = 0; index < entities->size(); ++index) {
                const auto& entry = (*entities)[index];
                std::string reason = "is invalid";
                auto record = ParseEntityRecord(entry, reason);
                if (!record) {
                    error = "Could not load scene '" + filePath.string() + "': entities[" +
                            std::to_string(index) + "] " + reason;
                    return nullptr;
                }

                const auto entityID = record->ID.GetValue();
                try {
                    const Entity entity = loaded->CreateEntityWithUUID(record->ID, record->Name);
                    loaded->GetEntityTransform(entity) = record->Transform;
                    if (record->MeshRenderer) {
                        static_cast<void>(loaded->AddComponent<MeshRendererComponent>(
                            entity, *record->MeshRenderer));
                    }
                    records.push_back(std::move(*record));
                } catch (const std::exception& exception) {
                    error = "Could not load scene '" + filePath.string() + "': entities[" +
                            std::to_string(index) + "] (id " + std::to_string(entityID) +
                            ") failed: " + exception.what();
                    return nullptr;
                }
            }

            for (const ParsedEntityRecord& record : records) {
                if (!record.ParentID) {
                    continue;
                }

                const Entity child = loaded->FindEntityByUUID(record.ID);
                const Entity parent = loaded->FindEntityByUUID(*record.ParentID);
                if (!parent.IsValid()) {
                    error = "Could not load scene '" + filePath.string() + "': entity " +
                            std::to_string(record.ID.GetValue()) + " references missing parent " +
                            std::to_string(record.ParentID->GetValue());
                    return nullptr;
                }
                if (!loaded->SetParent(child, parent)) {
                    error = "Could not load scene '" + filePath.string() + "': entity " +
                            std::to_string(record.ID.GetValue()) +
                            " has a cyclic parent relationship";
                    return nullptr;
                }
            }

            return loaded;
        } catch (const std::exception& exception) {
            error = "Could not load scene '" + filePath.string() + "': " + exception.what();
            return nullptr;
        }
    }
}
