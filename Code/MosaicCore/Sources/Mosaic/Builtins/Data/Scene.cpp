#include "Mosaic/Builtins/Data/Scene.hpp"

#include <cmath>
#include <sstream>

namespace Mosaic::Math
{
    Matrix4x4 Quaternion::toMatrix() const
    {
        Matrix4x4 result = Matrix4x4::identity();

        float x2 = x * 2.0f;
        float y2 = y * 2.0f;
        float z2 = z * 2.0f;
        float xx = x * x2;
        float xy = x * y2;
        float xz = x * z2;
        float yy = y * y2;
        float yz = y * z2;
        float zz = z * z2;
        float wx = w * x2;
        float wy = w * y2;
        float wz = w * z2;

        result(0, 0) = 1.0f - (yy + zz);
        result(0, 1) = xy - wz;
        result(0, 2) = xz + wy;
        result(0, 3) = 0.0f;

        result(1, 0) = xy + wz;
        result(1, 1) = 1.0f - (xx + zz);
        result(1, 2) = yz - wx;
        result(1, 3) = 0.0f;

        result(2, 0) = xz - wy;
        result(2, 1) = yz + wx;
        result(2, 2) = 1.0f - (xx + yy);
        result(2, 3) = 0.0f;

        result(3, 0) = 0.0f;
        result(3, 1) = 0.0f;
        result(3, 2) = 0.0f;
        result(3, 3) = 1.0f;

        return result;
    }
}

namespace Mosaic::Data
{
    size_t Accessor::getComponentSize() const
    {
        switch (componentType)
        {
            case Math::ComponentType::Int8:
            case Math::ComponentType::UInt8:
                return 1;
            case Math::ComponentType::Int16:
            case Math::ComponentType::UInt16:
                return 2;
            case Math::ComponentType::UInt32:
            case Math::ComponentType::Float32:
                return 4;
            default:
                return 0;
        }
    }

    size_t Accessor::getElementSize() const
    {
        size_t componentSize = getComponentSize();
        size_t componentCount = static_cast<size_t>(type);
        return componentSize * componentCount;
    }

    Math::Matrix4x4 Node::getLocalTransform() const
    {
        if (matrix.hasValue())
        {
            return matrix.getValue();
        }

        // Build TRS matrix: T * R * S (applied right-to-left in matrix multiplication)
        auto t = translation.getValueOr(Math::Vector3::zero());
        auto r = rotation.getValueOr(Math::Quaternion::identity());
        auto s = scale.getValueOr(Math::Vector3::one());

        // Scale matrix
        Math::Matrix4x4 S = Math::Matrix4x4::identity();
        S(0, 0) = s[0];
        S(1, 1) = s[1];
        S(2, 2) = s[2];

        // Rotation matrix from quaternion
        Math::Matrix4x4 R = r.toMatrix();

        // Translation matrix
        Math::Matrix4x4 T = Math::Matrix4x4::identity();
        T(0, 3) = t[0];
        T(1, 3) = t[1];
        T(2, 3) = t[2];

        // Combine: T * R * S
        return T * R * S;
    }

    bool Node::hasTransform() const
    {
        return translation.hasValue() || rotation.hasValue() || scale.hasValue() || matrix.hasValue();
    }

    // Scene implementation
    String Scene::generateID(String const& prefix)
    {
        std::ostringstream oss;
        oss << prefix << "_" << nextID++;
        return oss.str();
    }

    String Scene::addBuffer(const Buffer& buffer)
    {
        Buffer copy = buffer;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("buffer"));
        }
        String id = copy.getID();
        buffers[id] = std::move(copy);
        return id;
    }

    String Scene::addBufferView(const BufferView& bufferView)
    {
        BufferView copy = bufferView;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("bufferView"));
        }
        String id = copy.getID();
        bufferViews[id] = std::move(copy);
        return id;
    }

    String Scene::addAccessor(const Accessor& accessor)
    {
        Accessor copy = accessor;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("accessor"));
        }
        String id = copy.getID();
        accessors[id] = std::move(copy);
        return id;
    }

    String Scene::addImage(const Image& image)
    {
        Image copy = image;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("image"));
        }
        String id = copy.getID();
        images[id] = std::move(copy);
        return id;
    }

    String Scene::addTexture(const Texture& texture)
    {
        Texture copy = texture;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("texture"));
        }
        String id = copy.getID();
        textures[id] = std::move(copy);
        return id;
    }

    String Scene::addMaterial(const Material& material)
    {
        Material copy = material;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("material"));
        }
        String id = copy.getID();
        materials[id] = std::move(copy);
        return id;
    }

    String Scene::addMesh(const Mesh& mesh)
    {
        Mesh copy = mesh;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("mesh"));
        }
        String id = copy.getID();
        meshes[id] = std::move(copy);
        return id;
    }

    String Scene::addNode(const Node& node)
    {
        Node copy = node;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("node"));
        }
        String id = copy.getID();
        nodes[id] = std::move(copy);
        return id;
    }

    String Scene::addCamera(const Camera& camera)
    {
        Camera copy = camera;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("camera"));
        }
        String id = copy.getID();
        cameras[id] = std::move(copy);
        return id;
    }

    String Scene::addAnimation(const Animation& animation)
    {
        Animation copy = animation;
        if (copy.getID().isEmpty())
        {
            copy.setID(generateID("animation"));
        }
        String id = copy.getID();
        animations[id] = std::move(copy);
        return id;
    }

    // Efficient buffer data access (like real-world glTF usage)
    BufferData Scene::getBufferData(String const& accessorID) const
    {
        const Accessor* accessor = getAccessor(accessorID);
        if (!accessor)
        {
            return BufferData{};
        }

        const BufferView* bufferView = getBufferView(accessor->bufferViewID);
        if (!bufferView)
        {
            return BufferData{};
        }

        const Buffer* buffer = getBuffer(bufferView->bufferID);
        if (!buffer)
        {
            return BufferData{};
        }

        // Calculate direct pointer to data
        const uint8* dataPtr = buffer->data + bufferView->byteOffset + accessor->byteOffset;

        BufferData result;
        result.data = dataPtr;
        result.count = accessor->count;
        result.byteStride = bufferView->byteStride;
        result.componentType = accessor->componentType;
        result.accessorType = accessor->type;

        return result;
    }

    // Convenient mesh attribute access
    BufferData Scene::getMeshPositions(String const& meshID, size_t primitiveIndex) const
    {
        const Mesh* mesh = getMesh(meshID);
        if (!mesh || primitiveIndex >= mesh->primitives.getCount())
        {
            return BufferData{};
        }

        const auto& primitive = mesh->primitives[primitiveIndex];
        auto posIt = primitive.attributes.findFirst("POSITION");
        if (posIt == primitive.attributes.end())
        {
            return BufferData{};
        }

        return getBufferData(posIt->second);
    }

    BufferData Scene::getMeshNormals(String const& meshID, size_t primitiveIndex) const
    {
        const Mesh* mesh = getMesh(meshID);
        if (!mesh || primitiveIndex >= mesh->primitives.getCount())
        {
            return BufferData{};
        }

        const auto& primitive = mesh->primitives[primitiveIndex];
        auto normalIt = primitive.attributes.findFirst("NORMAL");
        if (normalIt == primitive.attributes.end())
        {
            return BufferData{};
        }

        return getBufferData(normalIt->second);
    }

    BufferData Scene::getMeshTexCoords(String const& meshID, size_t primitiveIndex) const
    {
        const Mesh* mesh = getMesh(meshID);
        if (!mesh || primitiveIndex >= mesh->primitives.getCount())
        {
            return BufferData{};
        }

        const auto& primitive = mesh->primitives[primitiveIndex];
        auto uvIt = primitive.attributes.findFirst("TEXCOORD_0");
        if (uvIt == primitive.attributes.end())
        {
            return BufferData{};
        }

        return getBufferData(uvIt->second);
    }

    BufferData Scene::getMeshColors(String const& meshID, size_t primitiveIndex) const
    {
        const Mesh* mesh = getMesh(meshID);
        if (!mesh || primitiveIndex >= mesh->primitives.getCount())
        {
            return BufferData{};
        }

        const auto& primitive = mesh->primitives[primitiveIndex];
        auto colorIt = primitive.attributes.findFirst("COLOR_0");
        if (colorIt == primitive.attributes.end())
        {
            return BufferData{};
        }

        return getBufferData(colorIt->second);
    }

    BufferData Scene::getMeshIndices(String const& meshID, size_t primitiveIndex) const
    {
        const Mesh* mesh = getMesh(meshID);
        if (!mesh || primitiveIndex >= mesh->primitives.getCount())
        {
            return BufferData{};
        }

        const auto& primitive = mesh->primitives[primitiveIndex];
        if (primitive.indicesID.isEmpty())
        {
            return BufferData{};
        }

        return getBufferData(primitive.indicesID);
    }

    Math::Matrix4x4 Scene::getNodeWorldTransform(String const& nodeId) const
    {
        const Node* node = getNode(nodeId);
        if (!node)
        {
            return Math::Matrix4x4::identity();
        }

        // Get local transform
        Math::Matrix4x4 localTransform = node->getLocalTransform();

        // If no parent, return local transform
        if (node->parentId.isEmpty())
        {
            return localTransform;
        }

        // Recursively get parent's world transform
        Math::Matrix4x4 parentWorldTransform = getNodeWorldTransform(node->parentId);

        // Combine: Parent * Local
        return parentWorldTransform * localTransform;
    }

    Vector<String> Scene::getAllImageIDs() const
    {
        Vector<String> ids;
        ids.reserve(images.getCount());
        for (const auto& [id, image] : images)
        {
            ids.append(id);
        }
        return ids;
    }

    Vector<String> Scene::getAllTextureIDs() const
    {
        Vector<String> ids;
        ids.reserve(textures.getCount());
        for (const auto& [id, texture] : textures)
        {
            ids.append(id);
        }
        return ids;
    }

    Vector<String> Scene::getAllMeshIDs() const
    {
        Vector<String> ids;
        ids.reserve(meshes.getCount());
        for (const auto& [id, mesh] : meshes)
        {
            ids.append(id);
        }
        return ids;
    }

    Vector<String> Scene::getAllMaterialIDs() const
    {
        Vector<String> ids;
        ids.reserve(materials.getCount());
        for (const auto& [id, material] : materials)
        {
            ids.append(id);
        }
        return ids;
    }

    Vector<String> Scene::getAllNodeIDs() const
    {
        Vector<String> ids;
        ids.reserve(nodes.getCount());
        for (const auto& [id, node] : nodes)
        {
            ids.append(id);
        }
        return ids;
    }

    Vector<String> Scene::getAllAnimationIDs() const
    {
        Vector<String> ids;
        ids.reserve(animations.getCount());
        for (const auto& [id, animation] : animations)
        {
            ids.append(id);
        }
        return ids;
    }

    // Scene validation
    bool Scene::isValid() const
    {
        return !buffers.isEmpty() || !meshes.isEmpty() || !materials.isEmpty();
    }

    // Essential accessor methods (needed by other Scene methods)
    const Buffer* Scene::getBuffer(String const& id) const
    {
        auto it = buffers.findFirstOf(id);
        return (it != buffers.end()) ? &it->second : nullptr;
    }

    const BufferView* Scene::getBufferView(String const& id) const
    {
        auto it = bufferViews.findFirstOf(id);
        return (it != bufferViews.end()) ? &it->second : nullptr;
    }

    const Accessor* Scene::getAccessor(String const& id) const
    {
        auto it = accessors.findFirstOf(id);
        return (it != accessors.end()) ? &it->second : nullptr;
    }

    const Image* Scene::getImage(String const& id) const
    {
        auto it = images.findFirstOf(id);
        return (it != images.end()) ? &it->second : nullptr;
    }

    const Texture* Scene::getTexture(String const& id) const
    {
        auto it = textures.findFirstOf(id);
        return (it != textures.end()) ? &it->second : nullptr;
    }

    const Material* Scene::getMaterial(String const& id) const
    {
        auto it = materials.findFirstOf(id);
        return (it != materials.end()) ? &it->second : nullptr;
    }

    const Mesh* Scene::getMesh(String const& id) const
    {
        auto it = meshes.findFirstOf(id);
        return (it != meshes.end()) ? &it->second : nullptr;
    }

    const Node* Scene::getNode(String const& id) const
    {
        auto it = nodes.findFirstOf(id);
        return (it != nodes.end()) ? &it->second : nullptr;
    }

    const Camera* Scene::getCamera(String const& id) const
    {
        auto it = cameras.findFirstOf(id);
        return (it != cameras.end()) ? &it->second : nullptr;
    }

    const Animation* Scene::getAnimation(String const& id) const
    {
        auto it = animations.findFirstOf(id);
        return (it != animations.end()) ? &it->second : nullptr;
    }

    // Mutable accessor methods (needed by providers)
    Buffer* Scene::getBuffer(String const& id)
    {
        auto it = buffers.findFirstOf(id);
        return (it != buffers.end()) ? &it->second : nullptr;
    }

    BufferView* Scene::getBufferView(String const& id)
    {
        auto it = bufferViews.findFirstOf(id);
        return (it != bufferViews.end()) ? &it->second : nullptr;
    }

    Accessor* Scene::getAccessor(String const& id)
    {
        auto it = accessors.findFirstOf(id);
        return (it != accessors.end()) ? &it->second : nullptr;
    }

    Image* Scene::getImage(String const& id)
    {
        auto it = images.findFirstOf(id);
        return (it != images.end()) ? &it->second : nullptr;
    }

    Texture* Scene::getTexture(String const& id)
    {
        auto it = textures.findFirstOf(id);
        return (it != textures.end()) ? &it->second : nullptr;
    }

    Material* Scene::getMaterial(String const& id)
    {
        auto it = materials.findFirstOf(id);
        return (it != materials.end()) ? &it->second : nullptr;
    }

    Mesh* Scene::getMesh(String const& id)
    {
        auto it = meshes.findFirstOf(id);
        return (it != meshes.end()) ? &it->second : nullptr;
    }

    Node* Scene::getNode(String const& id)
    {
        auto it = nodes.findFirstOf(id);
        return (it != nodes.end()) ? &it->second : nullptr;
    }

    Camera* Scene::getCamera(String const& id)
    {
        auto it = cameras.findFirstOf(id);
        return (it != cameras.end()) ? &it->second : nullptr;
    }

    Animation* Scene::getAnimation(String const& id)
    {
        auto it = animations.findFirstOf(id);
        return (it != animations.end()) ? &it->second : nullptr;
    }

    // Animation evaluation and interpolation
    void Scene::evaluateAnimation(String const& animationID, float time)
    {
        const Animation* animation = getAnimation(animationID);
        if (!animation)
            return;

        // Wrap time based on animation duration
        float wrappedTime = time;
        if (animation->duration > 0.0f)
        {
            wrappedTime = fmod(time, animation->duration);
            if (wrappedTime < 0.0f)
                wrappedTime += animation->duration;
        }

        // Evaluate each channel
        for (const auto& channel : animation->channels)
        {
            Node* targetNode = getNode(channel.targetNodeID);
            if (!targetNode)
                continue;

            switch (channel.targetPath)
            {
                case AnimationChannel::TargetPath::Translation:
                {
                    if (!channel.translationKeyframes.isEmpty())
                    {
                        Math::Vector3 value = interpolateVector3(channel.translationKeyframes, wrappedTime);
                        targetNode->translation = value;
                    }
                    break;
                }
                case AnimationChannel::TargetPath::Rotation:
                {
                    if (!channel.rotationKeyframes.isEmpty())
                    {
                        Math::Quaternion value = interpolateQuaternion(channel.rotationKeyframes, wrappedTime);
                        targetNode->rotation = value;
                    }
                    break;
                }
                case AnimationChannel::TargetPath::Scale:
                {
                    if (!channel.scaleKeyframes.isEmpty())
                    {
                        Math::Vector3 value = interpolateVector3(channel.scaleKeyframes, wrappedTime);
                        targetNode->scale = value;
                    }
                    break;
                }
                case AnimationChannel::TargetPath::Weights:
                {
                    if (!channel.weightsKeyframes.isEmpty())
                    {
                        Vector<float> value = interpolateWeights(channel.weightsKeyframes, wrappedTime);
                        targetNode->weights = value;
                    }
                    break;
                }
            }
        }
    }

    void Scene::evaluateAllAnimations(float time)
    {
        for (const auto& [animationID, animation] : animations)
        {
            evaluateAnimation(animationID, time);
        }
    }

    Math::Vector3 Scene::interpolateVector3(const Vector<Keyframe<Math::Vector3>>& keyframes, float time) const
    {
        if (keyframes.isEmpty())
            return Math::Vector3::zero();
        if (keyframes.getCount() == 1)
            return keyframes[0].value;

        auto [index0, index1] = findKeyframeIndices(keyframes, time);

        if (index0 == index1)
            return keyframes[index0].value;

        const auto& keyframe0 = keyframes[index0];
        const auto& keyframe1 = keyframes[index1];

        // Calculate interpolation factor
        float t = (time - keyframe0.time) / (keyframe1.time - keyframe0.time);
        t = std::max(0.0f, std::min(1.0f, t));

        switch (keyframe0.interpolation)
        {
            case Keyframe<Math::Vector3>::Interpolation::Step:
                return keyframe0.value;
            case Keyframe<Math::Vector3>::Interpolation::Linear:
            default:
                return lerp(keyframe0.value, keyframe1.value, t);
            case Keyframe<Math::Vector3>::Interpolation::CubicSpline:
                // TODO: Implement cubic spline interpolation
                return lerp(keyframe0.value, keyframe1.value, t);
        }
    }

    Math::Quaternion Scene::interpolateQuaternion(const Vector<Keyframe<Math::Quaternion>>& keyframes, float time) const
    {
        if (keyframes.isEmpty())
            return Math::Quaternion::identity();
        if (keyframes.getCount() == 1)
            return keyframes[0].value;

        auto [index0, index1] = findKeyframeIndices(keyframes, time);

        if (index0 == index1)
            return keyframes[index0].value;

        const auto& keyframe0 = keyframes[index0];
        const auto& keyframe1 = keyframes[index1];

        // Calculate interpolation factor
        float t = (time - keyframe0.time) / (keyframe1.time - keyframe0.time);
        t = std::max(0.0f, std::min(1.0f, t));

        switch (keyframe0.interpolation)
        {
            case Keyframe<Math::Quaternion>::Interpolation::Step:
                return keyframe0.value;
            case Keyframe<Math::Quaternion>::Interpolation::Linear:
            default:
                return slerp(keyframe0.value, keyframe1.value, t);
            case Keyframe<Math::Quaternion>::Interpolation::CubicSpline:
                // TODO: Implement cubic spline interpolation
                return slerp(keyframe0.value, keyframe1.value, t);
        }
    }

    Vector<float> Scene::interpolateWeights(const Vector<Keyframe<Vector<float>>>& keyframes, float time) const
    {
        if (keyframes.isEmpty())
            return {};
        if (keyframes.getCount() == 1)
            return keyframes[0].value;

        auto [index0, index1] = findKeyframeIndices(keyframes, time);

        if (index0 == index1)
            return keyframes[index0].value;

        const auto& keyframe0 = keyframes[index0];
        const auto& keyframe1 = keyframes[index1];

        // Calculate interpolation factor
        float t = (time - keyframe0.time) / (keyframe1.time - keyframe0.time);
        t = std::max(0.0f, std::min(1.0f, t));

        switch (keyframe0.interpolation)
        {
            case Keyframe<Vector<float>>::Interpolation::Step:
                return keyframe0.value;
            case Keyframe<Vector<float>>::Interpolation::Linear:
            default:
            {
                // Linear interpolation for each weight
                Vector<float> result;
                size_t count = std::min(keyframe0.value.getCount(), keyframe1.value.getCount());
                result.reserve(count);
                for (size_t i = 0; i < count; ++i)
                {
                    result.append(keyframe0.value[i] + t * (keyframe1.value[i] - keyframe0.value[i]));
                }
                return result;
            }
            case Keyframe<Vector<float>>::Interpolation::CubicSpline:
                // TODO: Implement cubic spline interpolation
                return keyframe0.value;
        }
    }

    // Animation interpolation helpers
    template <typename T>
    T Scene::lerp(const T& a, const T& b, float t) const
    {
        T result;
        for (size_t i = 0; i < a.data.getCount(); ++i)
        {
            result.data[i] = a.data[i] + t * (b.data[i] - a.data[i]);
        }
        return result;
    }

    Math::Quaternion Scene::slerp(const Math::Quaternion& a, const Math::Quaternion& b, float t) const
    {
        float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;

        // If the dot product is negative, the quaternions are more than 90 degrees apart.
        // So we can invert one to reduce spinning.
        Math::Quaternion b2 = b;
        if (dot < 0.0f)
        {
            b2.x = -b.x;
            b2.y = -b.y;
            b2.z = -b.z;
            b2.w = -b.w;
            dot = -dot;
        }

        // If the inputs are too close for comfort, linearly interpolate
        if (dot > 0.9995f)
        {
            Math::Quaternion result;
            result.x = a.x + t * (b2.x - a.x);
            result.y = a.y + t * (b2.y - a.y);
            result.z = a.z + t * (b2.z - a.z);
            result.w = a.w + t * (b2.w - a.w);

            // Normalize the result
            float length = sqrt(result.x * result.x + result.y * result.y + result.z * result.z + result.w * result.w);
            if (length > 0.0f)
            {
                result.x /= length;
                result.y /= length;
                result.z /= length;
                result.w /= length;
            }

            return result;
        }

        // Calculate the angle between the quaternions
        float angle = acos(std::abs(dot));
        float sinAngle = sin(angle);

        if (sinAngle == 0.0f)
            return a;

        float factor0 = sin((1.0f - t) * angle) / sinAngle;
        float factor1 = sin(t * angle) / sinAngle;

        Math::Quaternion result;
        result.x = factor0 * a.x + factor1 * b2.x;
        result.y = factor0 * a.y + factor1 * b2.y;
        result.z = factor0 * a.z + factor1 * b2.z;
        result.w = factor0 * a.w + factor1 * b2.w;

        return result;
    }

    template <typename T>
    std::pair<size_t, size_t> Scene::findKeyframeIndices(const Vector<Keyframe<T>>& keyframes, float time) const
    {
        if (keyframes.isEmpty())
            return {0, 0};

        // Before first keyframe
        if (time <= keyframes[0].time)
            return {0, 0};

        // After last keyframe
        if (time >= keyframes.back().time)
            return {keyframes.getCount() - 1, keyframes.getCount() - 1};

        // Binary search for the right keyframe interval
        for (size_t i = 0; i < keyframes.getCount() - 1; ++i)
        {
            if (time >= keyframes[i].time && time <= keyframes[i + 1].time)
            {
                return {i, i + 1};
            }
        }

        return {0, 0};
    }

    // Explicit template instantiations
    template std::pair<size_t, size_t> Scene::findKeyframeIndices<Math::Vector3>(const Vector<Keyframe<Math::Vector3>>& keyframes, float time) const;
    template std::pair<size_t, size_t> Scene::findKeyframeIndices<Math::Quaternion>(const Vector<Keyframe<Math::Quaternion>>& keyframes, float time) const;
    template std::pair<size_t, size_t> Scene::findKeyframeIndices<Vector<float>>(const Vector<Keyframe<Vector<float>>>& keyframes, float time) const;

    template Math::Vector3 Scene::lerp<Math::Vector3>(const Math::Vector3& a, const Math::Vector3& b, float t) const;
}
