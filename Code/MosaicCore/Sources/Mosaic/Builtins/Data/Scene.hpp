#pragma once

#include "Mosaic/Core/Math.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <map>
#include <optional>

namespace Mosaic::Data
{
    // Base class for all scene entities
    class SceneEntity
    {
    protected:
        String id;
        String name;

    public:
        String const& getID() const
        {
            return id;
        }

        void setID(String const& newID)
        {
            id = newID;
        }

        String const& getName() const
        {
            return name;
        }

        void setName(String const& newName)
        {
            name = newName;
        }

        virtual bool isValid() const = 0;
        virtual ~SceneEntity() = default;
    };

    // Buffer management
    struct Buffer : public SceneEntity
    {
        Vector<uint8> data;
        String uri;
        size_t byteLength = 0;

        bool isValid() const override
        {
            return byteLength > 0 && byteLength <= data.getCount();
        }
    };

    struct BufferView : public SceneEntity
    {
        String bufferID;
        size_t byteOffset = 0;
        size_t byteLength = 0;
        size_t byteStride = 0;

        enum class Target : uint32
        {
            ArrayBuffer = 34962,
            ElementArrayBuffer = 34963
        };

        Optional<Target> target;

        bool isValid() const override
        {
            return !bufferID.isEmpty() && byteLength > 0;
        }
    };

    struct Accessor : public SceneEntity
    {
        String bufferViewID;
        size_t byteOffset = 0;
        Math::ComponentType componentType = Math::ComponentType::Float32;
        Math::AccessorType type = Math::AccessorType::Scalar;
        size_t count = 0;
        bool normalized = false;

        Vector<double> min;
        Vector<double> max;

        bool isValid() const override
        {
            return !bufferViewID.isEmpty() && count > 0;
        }

        size_t getElementSize() const;
        size_t getComponentSize() const;
    };

    struct Material : public SceneEntity
    {
        // PBR properties
        Math::Vector4 baseColorFactor = Math::Vector4::one();
        String baseColorTextureID;
        float metallicFactor = 1.0f;
        float roughnessFactor = 1.0f;
        String metallicRoughnessTextureID;

        String normalTextureID;
        float normalScale = 1.0f;

        String occlusionTextureID;
        float occlusionStrength = 1.0f;

        String emissiveTextureID;
        Math::Vector3 emissiveFactor = Math::Vector3::zero();

        enum class AlphaMode
        {
            Opaque,
            Mask,
            Blend
        };

        AlphaMode alphaMode = AlphaMode::Opaque;
        float alphaCutoff = 0.5f;

        bool doubleSided = false;
        bool unlit = false;

        bool isValid() const override
        {
            return true;
        }
    };

    struct Image : public SceneEntity
    {
        String uri;      // File path or data URI
        String mimeType; // "image/jpeg", "image/png", etc.

        // For embedded images (data URIs or buffer views)
        String bufferViewID; // Optional: reference to buffer view for binary data

        bool isValid() const override
        {
            return !uri.isEmpty() || !bufferViewID.isEmpty();
        }
    };

    struct Texture : public SceneEntity
    {
        String imageID; // Reference to Image

        // Sampling parameters
        enum class MagFilter : uint32
        {
            Nearest = 9728,
            Linear = 9729
        };
        enum class MinFilter : uint32
        {
            Nearest = 9728,
            Linear = 9729,
            NearestMipmapNearest = 9984,
            LinearMipmapNearest = 9985,
            NearestMipmapLinear = 9986,
            LinearMipmapLinear = 9987
        };
        enum class WrapMode : uint32
        {
            ClampToEdge = 33071,
            MirroredRepeat = 33648,
            Repeat = 10497
        };

        Optional<MagFilter> magFilter;
        Optional<MinFilter> minFilter;
        WrapMode wrapS = WrapMode::Repeat;
        WrapMode wrapT = WrapMode::Repeat;

        bool isValid() const override
        {
            return imageID.isEmpty();
        }
    };

    struct MeshPrimitive : public SceneEntity
    {
        enum class Mode : uint32
        {
            Points = 0,
            Lines = 1,
            LineLoop = 2,
            LineStrip = 3,
            Triangles = 4,
            TriangleStrip = 5,
            TriangleFan = 6
        };

        std::map<String, String> attributes; // attribute name -> accessor ID
        String indicesID;                    // accessor ID for indices
        String materialID;                   // material ID
        Mode mode = Mode::Triangles;

        Vector<std::map<String, String>> targets; // morph targets

        bool isValid() const override
        {
            return attributes.findFirst("POSITION") != attributes.end();
        }
    };

    struct Mesh : public SceneEntity
    {
        Vector<MeshPrimitive> primitives;
        Vector<float> weights; // morph target weights

        bool isValid() const override
        {
            return !primitives.isEmpty();
        }
    };

    struct Node : public SceneEntity
    {
        // Hierarchy
        Vector<String> childIDs;
        String parentId; // computed during scene setup

        // Transformation (TRS or Matrix)
        Optional<Math::Vector3> translation;
        Optional<Math::Quaternion> rotation;
        Optional<Math::Vector3> scale;
        Optional<Math::Matrix4x4> matrix;

        // Content references
        String meshID;
        String cameraID;
        String skinID;
        Vector<float> weights;

        bool isValid() const override
        {
            return true;
        }

        Math::Matrix4x4 getLocalTransform() const;
        bool hasTransform() const;
    };

    struct Camera : public SceneEntity
    {
        enum class Type
        {
            Perspective,
            Orthographic
        };
        Type type = Type::Perspective;

        // Perspective
        float fov = 45.0f;
        float aspectRatio = 0.0f; // 0 = auto
        float nearPlane = 0.1f;
        float farPlane = 1000.0f;

        // Orthographic
        float xmag = 1.0f;
        float ymag = 1.0f;

        bool isValid() const override
        {
            return nearPlane > 0.0f && farPlane > nearPlane;
        }
    };

    // Animation support
    template <typename T>
    struct Keyframe
    {
        float time;
        T value;

        enum class Interpolation
        {
            Linear,
            Step,
            CubicSpline
        };
        Interpolation interpolation = Interpolation::Linear;
    };

    struct AnimationChannel : public SceneEntity
    {
        String targetNodeID;

        enum class TargetPath
        {
            Translation,
            Rotation,
            Scale,
            Weights
        };
        TargetPath targetPath = TargetPath::Translation;

        Vector<Keyframe<Math::Vector3>> translationKeyframes;
        Vector<Keyframe<Math::Quaternion>> rotationKeyframes;
        Vector<Keyframe<Math::Vector3>> scaleKeyframes;
        Vector<Keyframe<Vector<float>>> weightsKeyframes;

        bool isValid() const override
        {
            return !targetNodeID.isEmpty();
        }
    };

    struct Animation : public SceneEntity
    {
        float duration = 0.0f;
        Vector<AnimationChannel> channels;

        bool isValid() const override
        {
            return duration > 0.0f && !channels.isEmpty();
        }
    };

    // Efficient buffer data access (like real-world glTF usage)
    struct BufferData
    {
        const uint8* data = nullptr;
        size_t count = 0;
        size_t byteStride = 0;
        Math::ComponentType componentType = Math::ComponentType::Float32;
        Math::AccessorType accessorType = Math::AccessorType::Scalar;

        // Direct typed access for common cases
        const float* asFloat() const
        {
            return reinterpret_cast<const float*>(data);
        }
        const uint32* asUInt32() const
        {
            return reinterpret_cast<const uint32*>(data);
        }
        const uint16_t* asUInt16() const
        {
            return reinterpret_cast<const uint16_t*>(data);
        }
        const uint8* asUInt8() const
        {
            return data;
        }

        bool isValid() const
        {
            return data != nullptr && count > 0;
        }

        // Get element at index (handles stride)
        const uint8* getElement(size_t index) const
        {
            return data + index * (byteStride > 0 ? byteStride : getElementSize());
        }

        size_t getElementSize() const
        {
            size_t componentSize = (componentType == Math::ComponentType::Float32) ? 4 : (componentType == Math::ComponentType::UInt32) ? 4
                                                                                   : (componentType == Math::ComponentType::UInt16)     ? 2
                                                                                                                                        : 1;
            size_t componentCount = static_cast<size_t>(accessorType);
            return componentSize * componentCount;
        }
    };

    // Main Scene container
    class Scene
    {
    private:
        std::map<String, Buffer> buffers;
        std::map<String, BufferView> bufferViews;
        std::map<String, Accessor> accessors;
        std::map<String, Image> images;
        std::map<String, Texture> textures;
        std::map<String, Material> materials;
        std::map<String, Mesh> meshes;
        std::map<String, Node> nodes;
        std::map<String, Camera> cameras;
        std::map<String, Animation> animations;

        Vector<String> rootNodeIDs;
        String defaultNodeID;

        // ID generation
        uint32 nextID = 0;
        String generateID(String const& prefix = "entity");

    public:
        // Factory methods
        String addBuffer(const Buffer& buffer);
        String addBufferView(const BufferView& bufferView);
        String addAccessor(const Accessor& accessor);
        String addImage(const Image& image);
        String addTexture(const Texture& texture);
        String addMaterial(const Material& material);
        String addMesh(const Mesh& mesh);
        String addNode(const Node& node);
        String addCamera(const Camera& camera);
        String addAnimation(const Animation& animation);

        // Accessors (const)
        const Buffer* getBuffer(String const& id) const;
        const BufferView* getBufferView(String const& id) const;
        const Accessor* getAccessor(String const& id) const;
        const Image* getImage(String const& id) const;
        const Texture* getTexture(String const& id) const;
        const Material* getMaterial(String const& id) const;
        const Mesh* getMesh(String const& id) const;
        const Node* getNode(String const& id) const;
        const Camera* getCamera(String const& id) const;
        const Animation* getAnimation(String const& id) const;

        // Accessors (mutable)
        Buffer* getBuffer(String const& id);
        BufferView* getBufferView(String const& id);
        Accessor* getAccessor(String const& id);
        Image* getImage(String const& id);
        Texture* getTexture(String const& id);
        Material* getMaterial(String const& id);
        Mesh* getMesh(String const& id);
        Node* getNode(String const& id);
        Camera* getCamera(String const& id);
        Animation* getAnimation(String const& id);

        // Scene validation and info
        bool isValid() const;

        // Counts
        size_t getBufferCount() const
        {
            return buffers.getCount();
        }
        size_t getImageCount() const
        {
            return images.getCount();
        }
        size_t getTextureCount() const
        {
            return textures.getCount();
        }
        size_t getMaterialCount() const
        {
            return materials.getCount();
        }
        size_t getMeshCount() const
        {
            return meshes.getCount();
        }
        size_t getNodeCount() const
        {
            return nodes.getCount();
        }
        size_t getCameraCount() const
        {
            return cameras.getCount();
        }
        size_t getAnimationCount() const
        {
            return animations.getCount();
        }

        // Root nodes
        const Vector<String>& getRootNodeIDs() const
        {
            return rootNodeIDs;
        }
        void setRootNodeIDs(const Vector<String>& ids)
        {
            rootNodeIDs = ids;
        }

        // Default node
        String const& getDefaultNodeID() const
        {
            return defaultNodeID;
        }
        void setDefaultNodeID(String const& id)
        {
            defaultNodeID = id;
        }

        // Efficient buffer data access (like real-world glTF usage)
        BufferData getBufferData(String const& accessorID) const;

        // Convenient mesh attribute access (no allocation/conversion)
        BufferData getMeshPositions(String const& meshID, size_t primitiveIndex = 0) const;
        BufferData getMeshNormals(String const& meshID, size_t primitiveIndex = 0) const;
        BufferData getMeshTexCoords(String const& meshID, size_t primitiveIndex = 0) const;
        BufferData getMeshColors(String const& meshID, size_t primitiveIndex = 0) const;
        BufferData getMeshIndices(String const& meshID, size_t primitiveIndex = 0) const;

        // Transform computation
        Math::Matrix4x4 getNodeWorldTransform(String const& nodeId) const;

        // Get all image IDs for iteration
        Vector<String> getAllImageIDs() const;

        // Get all texture IDs for iteration
        Vector<String> getAllTextureIDs() const;

        // Get all mesh IDs for iteration
        Vector<String> getAllMeshIDs() const;

        // Get all material IDs for iteration
        Vector<String> getAllMaterialIDs() const;

        // Get all node IDs for iteration
        Vector<String> getAllNodeIDs() const;

        // Get all animation IDs for iteration
        Vector<String> getAllAnimationIDs() const;

        // Animation evaluation and playback
        void evaluateAnimation(String const& animationID, float time);
        void evaluateAllAnimations(float time);
        Math::Vector3 interpolateVector3(const Vector<Keyframe<Math::Vector3>>& keyframes, float time) const;
        Math::Quaternion interpolateQuaternion(const Vector<Keyframe<Math::Quaternion>>& keyframes, float time) const;
        Vector<float> interpolateWeights(const Vector<Keyframe<Vector<float>>>& keyframes, float time) const;

    private:
        // Animation interpolation helpers
        template <typename T>
        T lerp(const T& a, const T& b, float t) const;
        Math::Quaternion slerp(const Math::Quaternion& a, const Math::Quaternion& b, float t) const;

        // Find keyframe indices for given time
        template <typename T>
        std::pair<size_t, size_t> findKeyframeIndices(const Vector<Keyframe<T>>& keyframes, float time) const;
    };
}
