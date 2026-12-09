#include "ProjectLight/Scene/SceneSerializer.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <exception>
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

    nlohmann::json SerializeTransform(const ProjectLight::TransformComponent& transform) {
        const auto allFinite = [](const glm::vec3& value) {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        };

        if (!allFinite(transform.Translation) || !allFinite(transform.Rotation) ||
            !allFinite(transform.Scale)) {
            throw std::invalid_argument{"Entity transform contains a non-finite value"};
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
                              {"transform", SerializeTransform(transform)}};

        if (parentId.has_value()) {
            entity["parent"] = std::to_string(parentId->GetValue());
        }

        if (meshRenderer != nullptr) {
            if (!meshRenderer->MeshAsset.IsValid()) {
                throw std::invalid_argument{"Mesh renderer has invalid mesh asset handle"};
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

        return {{"version", 1}, {"entities", std::move(entities)}};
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
    ParseMeshRenderer(const nlohmann::json& value) {
        if (!value.is_object() || value.size() != 2) {
            return std::nullopt;
        }

        const auto meshAssetValue = value.find("meshAsset");
        const auto visibleValue = value.find("visible");
        if (meshAssetValue == value.end() || visibleValue == value.end() ||
            !visibleValue->is_boolean()) {
            return std::nullopt;
        }

        const auto meshAsset = ParseAssetHandle(*meshAssetValue);
        if (!meshAsset) {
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

    std::optional<ProjectLight::TransformComponent> ParseTransform(const nlohmann::json& value) {
        if (!value.is_object() || value.size() != 3) {
            return std::nullopt;
        }

        const auto translationValue = value.find("translation");
        const auto rotationValue = value.find("rotationDegrees");
        const auto scaleValue = value.find("scale");
        if (translationValue == value.end() || rotationValue == value.end() ||
            scaleValue == value.end()) {
            return std::nullopt;
        }

        const auto translation = ParseVec3(*translationValue);
        const auto rotation = ParseVec3(*rotationValue);
        const auto scale = ParseVec3(*scaleValue);
        if (!translation || !rotation || !scale) {
            return std::nullopt;
        }

        return ProjectLight::TransformComponent{*translation, *rotation, *scale};
    }

    std::optional<ParsedEntityRecord> ParseEntityRecord(const nlohmann::json& entity) {
        if (!entity.is_object()) {
            return std::nullopt;
        }

        const auto idValue = entity.find("id");
        const auto nameValue = entity.find("name");
        const auto parentValue = entity.find("parent");
        const auto transformValue = entity.find("transform");
        if (idValue == entity.end() || nameValue == entity.end() || parentValue == entity.end() ||
            transformValue == entity.end() || !nameValue->is_string()) {
            return std::nullopt;
        }

        const auto id = ParseUUID(*idValue);
        const auto transform = ParseTransform(*transformValue);
        if (!id || !transform) {
            return std::nullopt;
        }

        std::optional<ProjectLight::UUID> parentId;
        if (!parentValue->is_null()) {
            parentId = ParseUUID(*parentValue);
            if (!parentId || *parentId == *id) {
                return std::nullopt;
            }
        }

        std::optional<ProjectLight::MeshRendererComponent> meshRenderer;
        const auto rendererValue = entity.find("meshRenderer");
        if (rendererValue != entity.end()) {
            meshRenderer = ParseMeshRenderer(*rendererValue);
            if (!meshRenderer) {
                return std::nullopt;
            }
        }
        if (entity.size() != (meshRenderer ? 5U : 4U)) {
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
            error = std::string{"Could not serialize scene: "} + exception.what();
            return false;
        }

        std::ofstream output{filePath, std::ios::binary | std::ios::trunc};
        if (!output) {
            error = "Could not open scene file for writing: " + filePath.string();
            return false;
        }

        output << contents;
        output.close();
        if (!output) {
            error = "Could not write scene file: " + filePath.string();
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

        try {
            const nlohmann::json document = nlohmann::json::parse(input);
            if (!document.is_object()) {
                error = "Scene file root must be an object";
                return nullptr;
            }
            if (document.size() != 2) {
                error = "Invalid or unsupported scene format";
                return nullptr;
            }

            const auto version = document.find("version");
            const auto entities = document.find("entities");
            if (version == document.end() || !version->is_number_integer() || *version != 1 ||
                entities == document.end() || !entities->is_array()) {
                error = "Invalid or unsupported scene format";
                return nullptr;
            }
            auto loaded = std::make_unique<Scene>();
            std::vector<ParsedEntityRecord> records;
            records.reserve(entities->size());

            for (const auto& entry : *entities) {
                auto record = ParseEntityRecord(entry);
                if (!record) {
                    error = "Invalid entity record";
                    return nullptr;
                }

                const Entity entity = loaded->CreateEntityWithUUID(record->ID, record->Name);
                loaded->GetEntityTransform(entity) = record->Transform;
                if (record->MeshRenderer) {
                    static_cast<void>(
                        loaded->AddComponent<MeshRendererComponent>(entity, *record->MeshRenderer));
                }
                records.push_back(std::move(*record));
            }

            for (const ParsedEntityRecord& record : records) {
                if (!record.ParentID) {
                    continue;
                }

                const Entity child = loaded->FindEntityByUUID(record.ID);
                const Entity parent = loaded->FindEntityByUUID(*record.ParentID);
                if (!parent.IsValid() || !loaded->SetParent(child, parent)) {
                    error = "Missing or cyclic parent for entity " +
                            std::to_string(record.ID.GetValue());
                    return nullptr;
                }
            }

            return loaded;
        } catch (const std::exception& exception) {
            error = std::string{"Could not parse scene: "} + exception.what();
            return nullptr;
        }
    }
}
