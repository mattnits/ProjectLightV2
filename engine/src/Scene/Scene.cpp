#include "ProjectLight/Scene/Scene.h"

#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>
#include <stdexcept>
#include <utility>

#include "ProjectLight/Math/ModelMatrix.h"
#include "ProjectLight/Scene/Components/MeshRendererComponent.h"
#include "ProjectLight/Scene/Components/RelationshipComponent.h"
#include "ProjectLight/Scene/Components/TagComponent.h"
#include "ProjectLight/Scene/Components/UUIDComponent.h"

namespace ProjectLight
{
    Entity Scene::CreateEntity(std::string name) {
        return CreateEntityWithUUID(UUID{}, std::move(name));
    }

    Entity Scene::CreateEntityWithUUID(UUID id, std::string name) {
        if (!id.IsValid()) {
            throw std::invalid_argument("Entity UUID must not be zero");
        }
        if (FindEntityByUUID(id).IsValid()) {
            throw std::invalid_argument("Entity UUID already exists in this scene");
        }
        const entt::entity handle = m_Registry.create();
        try {
            m_Registry.emplace<UUIDComponent>(handle, UUIDComponent{.ID = id});
            m_Registry.emplace<TagComponent>(handle, TagComponent{
                                                         .Name = std::move(name),
                                                     });
            m_Registry.emplace<TransformComponent>(handle);
            m_Registry.emplace<RelationshipComponent>(handle);
        } catch (...) {
            m_Registry.destroy(handle);
            throw;
        }

        return Entity{handle, *this};
    }

    bool Scene::DestroyEntity(const Entity& entity) {
        if (!IsValid(entity)) {
            return false;
        }
        const entt::entity handle = entity.m_Handle;
        const entt::entity parent = m_Registry.get<RelationshipComponent>(handle).Parent;

        if (parent != entt::null) {
            RelationshipComponent& parentRelationship =
                m_Registry.get<RelationshipComponent>(parent);

            std::erase(parentRelationship.Children, handle);
        }

        DestroyEntityRecursive(handle);
        return true;
    }

    Entity Scene::DuplicateEntity(const Entity& source) {
        if (!IsValid(source)) {
            throw std::invalid_argument("Cannot duplicate an invalid entity");
        }
        Entity duplicate = CreateEntity(GetEntityName(source) + " Copy");
        try {
            GetEntityTransform(duplicate) = GetEntityTransform(source);
            if (HasComponent<MeshRendererComponent>(source)) {
                AddComponent<MeshRendererComponent>(duplicate,
                                                    GetComponent<MeshRendererComponent>(source));
            }
        } catch (...) {
            static_cast<void>(DestroyEntity(duplicate));
            throw;
        }

        return duplicate;
    }

    bool Scene::IsValid(const Entity& entity) const {
        return entity.m_Scene == this && entity.m_Handle != entt::null &&
               m_Registry.valid(entity.m_Handle);
    }

    const std::string& Scene::GetEntityName(const Entity& entity) const {
        if (!IsValid(entity)) {
            throw std::invalid_argument("Cannot get the name of an invalid entity");
        }

        return m_Registry.get<TagComponent>(entity.m_Handle).Name;
    }

    void Scene::SetEntityName(const Entity& entity, std::string name) {
        if (!IsValid(entity)) {
            throw std::invalid_argument("Cannot rename an invalid entity");
        }

        m_Registry.get<TagComponent>(entity.m_Handle).Name = std::move(name);
    }

    TransformComponent& Scene::GetEntityTransform(const Entity& entity) {
        if (!IsValid(entity)) {
            throw std::invalid_argument("Cannot get the transform of an invalid entity");
        }

        return m_Registry.get<TransformComponent>(entity.m_Handle);
    }

    const TransformComponent& Scene::GetEntityTransform(const Entity& entity) const {
        if (!IsValid(entity)) {
            throw std::invalid_argument("Cannot get the transform of an invalid entity");
        }

        return m_Registry.get<TransformComponent>(entity.m_Handle);
    }

    UUID Scene::GetEntityUUID(const Entity& entity) const {
        if (!IsValid(entity)) {
            throw std::invalid_argument("Cannot get the UUID of an invalid entity");
        }

        return m_Registry.get<UUIDComponent>(entity.m_Handle).ID;
    }

    Entity Scene::FindEntityByUUID(UUID id) {
        if (!id.IsValid()) {
            return {};
        }

        const auto view = m_Registry.view<UUIDComponent>();
        for (const entt::entity handle : view) {
            if (view.get<UUIDComponent>(handle).ID == id) {
                return Entity{handle, *this};
            }
        }

        return {};
    }

    Entity Scene::GetParent(const Entity& entity) {
        if (!IsValid(entity)) {
            throw std::invalid_argument("Cannot get the parent of an invalid entity");
        }
        const RelationshipComponent& relationship =
            m_Registry.get<RelationshipComponent>(entity.m_Handle);

        if (relationship.Parent == entt::null) {
            return {};
        }

        return Entity{relationship.Parent, *this};
    }

    std::size_t Scene::GetChildCount(const Entity& entity) const {
        if (!IsValid(entity)) {
            throw std::invalid_argument("Cannot get the children of an invalid entity");
        }

        return m_Registry.get<RelationshipComponent>(entity.m_Handle).Children.size();
    }

    bool Scene::SetParent(const Entity& child, const Entity& parent) {
        if (!IsValid(child) || !IsValid(parent) || child == parent) {
            return false;
        }
        RelationshipComponent& childRelationship =
            m_Registry.get<RelationshipComponent>(child.m_Handle);

        if (childRelationship.Parent == parent.m_Handle) {
            return true;
        }
        if (WouldCreateCycle(child.m_Handle, parent.m_Handle)) {
            return false;
        }
        RelationshipComponent& newParentRelationship =
            m_Registry.get<RelationshipComponent>(parent.m_Handle);

        // Add first because push_back can throw. If it does, the old relationship remains unchanged
        newParentRelationship.Children.push_back(child.m_Handle);

        if (childRelationship.Parent != entt::null) {
            RelationshipComponent& previousParentRelationship =
                m_Registry.get<RelationshipComponent>(childRelationship.Parent);

            std::erase(previousParentRelationship.Children, child.m_Handle);
        }

        childRelationship.Parent = parent.m_Handle;
        return true;
    }

    bool Scene::ClearParent(const Entity& child) {
        if (!IsValid(child)) {
            return false;
        }
        RelationshipComponent& childRelationship =
            m_Registry.get<RelationshipComponent>(child.m_Handle);
        if (childRelationship.Parent == entt::null) {
            return true;
        }

        RelationshipComponent& parentRelationship =
            m_Registry.get<RelationshipComponent>(childRelationship.Parent);
        std::erase(parentRelationship.Children, child.m_Handle);

        childRelationship.Parent = entt::null;
        return true;
    }

    Entity Scene::GetChild(const Entity& entity, std::size_t index) {
        if (!IsValid(entity)) {
            throw std::invalid_argument("Cannot get a child of an invalid entity");
        }

        const std::vector<entt::entity>& children =
            m_Registry.get<RelationshipComponent>(entity.m_Handle).Children;
        if (index >= children.size()) {
            throw std::out_of_range("Child index is outside the entity hierarchy");
        }

        return Entity{children[index], *this};
    }

    glm::mat4 Scene::GetLocalTransformMatrix(const Entity& entity) const {
        const TransformComponent& transform = GetEntityTransform(entity);
        return CreateModelMatrix(transform.Translation, transform.Rotation, transform.Scale);
    }

    bool Scene::SetWorldTranslation(const Entity& entity, const glm::vec3& worldTranslation) {
        if (!IsValid(entity)) {
            return false;
        }
        glm::vec3 localTranslation = worldTranslation;
        const Entity parent = GetParent(entity);

        if (IsValid(parent)) {
            const glm::mat4 parentWorld = GetWorldTransformMatrix(parent);
            const float determinant = glm::determinant(glm::mat3{parentWorld});
            if (!std::isfinite(determinant) || std::abs(determinant) <= 1.0e-6F) {
                return false;
            }

            const glm::vec4 localPosition =
                glm::inverse(parentWorld) * glm::vec4{worldTranslation, 1.0F};
            localTranslation = glm::vec3{localPosition};
        }

        if (!std::isfinite(localTranslation.x) || !std::isfinite(localTranslation.y) ||
            !std::isfinite(localTranslation.z)) {
            return false;
        }

        GetEntityTransform(entity).Translation = localTranslation;
        return true;
    }

    bool Scene::CanApplyWorldRotationDelta(const Entity& entity) const {
        if (!IsValid(entity)) {
            return false;
        }

        entt::entity parent = m_Registry.get<RelationshipComponent>(entity.m_Handle).Parent;
        while (parent != entt::null) {
            if (!m_Registry.valid(parent)) {
                return false;
            }
            const glm::vec3& scale = m_Registry.get<TransformComponent>(parent).Scale;

            if (!std::isfinite(scale.x) || !std::isfinite(scale.y) || !std::isfinite(scale.z) ||
                scale.x <= 0.0F || scale.y <= 0.0F || scale.z <= 0.0F) {
                return false;
            }

            const float largestScale = std::max({scale.x, scale.y, scale.z});
            constexpr float scaleTolerance = 1.0e-4F;
            if (std::abs(scale.x - scale.y) > scaleTolerance * largestScale ||
                std::abs(scale.x - scale.z) > scaleTolerance * largestScale) {
                return false;
            }
            parent = m_Registry.get<RelationshipComponent>(parent).Parent;
        }

        return true;
    }

    bool Scene::ApplyWorldRotationDelta(const Entity& entity, const glm::quat& worldDelta) {
        if (!CanApplyWorldRotationDelta(entity)) {
            return false;
        }
        const float deltaLengthSquared = glm::dot(worldDelta, worldDelta);
        if (!std::isfinite(deltaLengthSquared) || deltaLengthSquared <= 1.0e-12F) {
            return false;
        }

        glm::quat parentRotation{1.0F, 0.0F, 0.0F, 0.0F};
        for (Entity parent = GetParent(entity); IsValid(parent); parent = GetParent(parent)) {
            const glm::quat localParentRotation{glm::radians(GetEntityTransform(parent).Rotation)};
            parentRotation = localParentRotation * parentRotation;
        }
        parentRotation = glm::normalize(parentRotation);
        TransformComponent& transform = GetEntityTransform(entity);
        const glm::quat currentRotation{glm::radians(transform.Rotation)};
        const glm::quat nextRotation =
            glm::normalize(glm::inverse(parentRotation) * glm::normalize(worldDelta) *
                           parentRotation * currentRotation);
        const glm::vec3 nextDegrees = glm::degrees(glm::eulerAngles(nextRotation));

        if (!std::isfinite(nextDegrees.x) || !std::isfinite(nextDegrees.y) ||
            !std::isfinite(nextDegrees.z)) {
            return false;
        }

        transform.Rotation = nextDegrees;
        return true;
    }

    bool Scene::ApplyLocalScaleRatio(const Entity& entity, const glm::vec3& ratio) {
        if (!IsValid(entity)) {
            return false;
        }

        TransformComponent& transform = GetEntityTransform(entity);
        for (int axis = 0; axis < 3; ++axis) {
            if (!std::isfinite(transform.Scale[axis]) || transform.Scale[axis] == 0.0F ||
                !std::isfinite(ratio[axis]) || ratio[axis] <= 0.0F) {
                return false;
            }
        }
        const glm::vec3 nextScale = transform.Scale * ratio;
        for (int axis = 0; axis < 3; ++axis) {
            if (!std::isfinite(nextScale[axis]) || nextScale[axis] == 0.0F) {
                return false;
            }
        }

        transform.Scale = nextScale;
        return true;
    }

    glm::mat4 Scene::GetWorldTransformMatrix(const Entity& entity) const {
        glm::mat4 worldMatrix = GetLocalTransformMatrix(entity);
        entt::entity parent = m_Registry.get<RelationshipComponent>(entity.m_Handle).Parent;

        while (parent != entt::null) {
            if (!m_Registry.valid(parent)) {
                throw std::logic_error("Scene hierarchy contains an invalid parent");
            }
            const TransformComponent& parentTransform = m_Registry.get<TransformComponent>(parent);
            const glm::mat4 parentLocalMatrix = CreateModelMatrix(
                parentTransform.Translation, parentTransform.Rotation, parentTransform.Scale);

            worldMatrix = parentLocalMatrix * worldMatrix;
            parent = m_Registry.get<RelationshipComponent>(parent).Parent;
        }

        return worldMatrix;
    }

    bool Scene::WouldCreateCycle(entt::entity child, entt::entity proposedParent) const {
        entt::entity current = proposedParent;

        while (current != entt::null) {
            if (current == child) {
                return true;
            }

            current = m_Registry.get<RelationshipComponent>(current).Parent;
        }

        return false;
    }

    void Scene::DestroyEntityRecursive(entt::entity entity) {
        while (true) {
            const RelationshipComponent& relationship =
                m_Registry.get<RelationshipComponent>(entity);
            if (relationship.Children.empty()) {
                break;
            }

            const entt::entity child = relationship.Children.back();
            DestroyEntityRecursive(child);

            m_Registry.get<RelationshipComponent>(entity).Children.pop_back();
        }

        m_Registry.destroy(entity);
    }
}
