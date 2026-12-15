-- Geometry indices match the zero-based Surface links on GridSquare.
-- Scripts animate the render mesh without changing the authored grid.
local workspace, V, vertices, faces = ...
local offsets = {}
local vectorType = getmetatable(V.new(0, 0, 0))
for _, mesh in ipairs(workspace:GetChildren()) do
    if mesh.ClassName == "LevelGeometry" then
        mesh.VertexCount = vertices[0] and #vertices + 1 or 0
        mesh.FaceCount = faces[0] and #faces + 1 or 0
        -- Keep shared vertices in first-use order, independently per
        -- primitive kind and layer. Build once when the scene loads.
        local layers = { Background = {}, Environment = {}, World = {} }
        local function register(layer, face)
            local list = layer[face.Kind]
            if not list then
                list = { seen = {} }
                layer[face.Kind] = list
            end
            for _, index in ipairs(face) do
                if not list.seen[index] then
                    list.seen[index] = true
                    list[#list + 1] = index
                end
            end
        end
        for i = 0, mesh.FaceCount - 1 do
            local face = faces[i]
            local bits = math.floor(face.Flags / 2) % 4
            if bits == 0 then
                register(layers.World, face)
            end
            if bits % 2 == 1 then
                register(layers.Environment, face)
            end
            if bits >= 2 then
                register(layers.Background, face)
            end
        end
        for _, layer in pairs(layers) do
            for _, indices in pairs(layer) do
                indices.seen = nil
            end
        end
        function mesh:GetLayerVertices(name, kind)
            local layer = assert(layers[name], "Unknown render layer")
            local result = {}
            for i, index in ipairs(layer[kind] or {}) do
                result[i] = index
            end
            return result
        end
        function mesh:GetVertex(index)
            local p = assert(vertices[index], "Invalid vertex index")
            return V.new(p[1], p[2], p[3])
        end
        function mesh:GetFace(index)
            local f = assert(faces[index], "Invalid face index")
            return { Kind = f.Kind, Flags = f.Flags, Material = f.Material, Vertices = { unpack(f) } }
        end
        function mesh:SetVertexOffset(index, offset)
            assert(vertices[index], "Invalid vertex index")
            assert(offset == nil or getmetatable(offset) == vectorType, "Expected Vector3 or nil")
            offsets[index] = offset
        end
    end
end
return offsets
