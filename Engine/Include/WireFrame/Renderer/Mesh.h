#pragma once

#include "WireFrame/Core/Base.h"
#include "WireFrame/RHI/IBuffer.h"

#include <string>

namespace WireFrame {

class IRenderDevice;

// GPU-resident vertex+index buffer pair ready to draw. Vertex layout is fixed for now:
// position(3 floats) + color(3 floats), matching PipelineDesc::inputLayout in EditorApp.
// Attach to an entity via MeshComponent (see Scene/Components.h) to have it drawn each frame.
class WF_API Mesh {
public:
    static Ref<Mesh> CreateCube(IRenderDevice& device);

    // Loads a triangulated Wavefront OBJ file. There is no material/lighting pipeline yet, so
    // vertex color is derived per-face from that face's normal (flat-shaded, same debug-color
    // convention as CreateCube) rather than from anything in the OBJ's material library.
    // Returns nullptr and logs an error if the file can't be parsed.
    static Ref<Mesh> LoadFromFile(IRenderDevice& device, const std::string& path);

    Ref<IBuffer> vertexBuffer;
    Ref<IBuffer> indexBuffer;
    uint32_t indexCount = 0;
};

} // namespace WireFrame
