local bindValues, dimensions = ...
local Vector3 = {}
local vector = {}
function Vector3.new(x, y, z)
    return setmetatable({ X = x, Y = y, Z = z }, vector)
end
function vector.__add(a, b)
    return Vector3.new(a.X + b.X, a.Y + b.Y, a.Z + b.Z)
end
function vector.__sub(a, b)
    return Vector3.new(a.X - b.X, a.Y - b.Y, a.Z - b.Z)
end
function vector.__mul(v, s)
    if type(v) == "number" then
        do
            local nextV = s
            local nextS = v
            v = nextV
            s = nextS
        end
    end
    return Vector3.new(v.X * s, v.Y * s, v.Z * s)
end

-- A detached runtime object is kept alive only by its Lua references.
local instances = setmetatable({}, { __mode = "k" })
local instance = {}
function instance:FindFirstChild(name)
    for _, child in ipairs(self._children) do
        if child.Name == name then
            return child
        end
    end
end
function instance:GetChildren()
    return { unpack(self._children) }
end
function instance:GetDescendants()
    local result = {}
    local function visit(parent)
        for _, child in ipairs(parent._children) do
            result[#result + 1] = child
            if #child._children > 0 then
                visit(child)
            end
        end
    end
    visit(self)
    return result
end
local function remove(list, obj)
    for i, child in ipairs(list) do
        if child == obj then
            table.remove(list, i)
            break
        end
    end
end
function instance:Destroy()
    if not instances[self] or self.ClassName == nil then
        return
    end
    -- Authored children store Parent directly. Runtime children detach
    -- through their Parent setter, which also stops their sprite clock.
    if rawget(self, "Parent") then
        remove(self.Parent._children, self)
    end
    self.Parent = nil
    instances[self] = nil
    for _, child in ipairs(self:GetChildren()) do
        child:Destroy()
    end
end
local meta = {
    __index = function(obj, name)
        return instance[name] or instance.FindFirstChild(obj, name)
    end,
}

-- Keep Parent out of the raw table so every assignment updates both sides
-- of the relationship, including moves between two existing parents.
local function factory(sprites, initializeSprite)
    local serial = 0
    local function setActive(obj, active)
        if active then
            -- The frame interpolator compares the Lua address and Cut. An
            -- allocator may reuse an expired particle's address immediately.
            serial = serial + 1
            obj.Cut = serial
            table.insert(sprites, obj)
        else
            remove(sprites, obj)
        end
        for _, child in ipairs(obj._children) do
            setActive(child, active)
        end
    end
    local function reparent(obj, parent)
        assert(instances[obj], "Cannot parent a destroyed SpriteBillboard")
        assert(parent == nil or instances[parent], "Parent must be an instance or nil")
        local active = false
        local ancestor = parent
        while ancestor do
            assert(ancestor ~= obj, "Cannot parent an instance to itself or its descendants")
            active = active or ancestor.ClassName == "Workspace"
            ancestor = ancestor.Parent
        end
        local old = rawget(obj, "_parent")
        if old == parent then
            return
        end
        if old then
            remove(old._children, obj)
            setActive(obj, false)
        end
        rawset(obj, "_parent", parent)
        if parent then
            table.insert(parent._children, obj)
            if active then
                setActive(obj, true)
            end
        end
    end
    local billboard = {
        __index = function(obj, key)
            if key == "Parent" then
                return rawget(obj, "_parent")
            end
            if key == "ClassName" then
                return "SpriteBillboard"
            end
            return meta.__index(obj, key)
        end,
        __newindex = function(obj, key, value)
            if key == "Parent" then
                reparent(obj, value)
            elseif key == "ClassName" then
                error("ClassName is read-only", 2)
            else
                rawset(obj, key, value)
            end
        end,
    }
    return function(className, parent)
        assert(className == "SpriteBillboard", "Unsupported instance class: " .. tostring(className))
        local obj = setmetatable({ _children = {}, Name = className }, billboard)
        instances[obj] = true
        initializeSprite(obj)
        obj.Parent = parent
        return obj
    end
end

local function property(text, lookup)
    if text:sub(1, 1) == "@" then
        return assert(lookup[tonumber(text:sub(2))], "Bad reference " .. text)
    end
    if text == "true" then
        return true
    end
    if text == "false" then
        return false
    end
    if tonumber(text) then
        return tonumber(text)
    end
    local value = text:match('^"(.*)"$')
    if value then
        return value
    end
    local x, y, z = text:match("^(%S+)%s+(%S+)%s+(%S+)$")
    if tonumber(x) and tonumber(y) and tonumber(z) then
        return Vector3.new(tonumber(x), tonumber(y), tonumber(z))
    end
    local a, b, c, d = text:match("^(%S+)%s+(%S+)%s+(%S+)%s+(%S+)$")
    if tonumber(a) and tonumber(b) and tonumber(c) and tonumber(d) then
        return dimensions.UDim2.new(tonumber(a), tonumber(b), tonumber(c), tonumber(d))
    end
    local u, v = text:match("^(%S+)%s+(%S+)$")
    if tonumber(u) and tonumber(v) then
        return dimensions.Vector2.new(tonumber(u), tonumber(v))
    end
    error("Invalid property value: " .. text)
end

local function tree(records)
    local game = setmetatable({ _children = {}, Name = "game" }, meta)
    instances[game] = true
    local lookup = { [0] = game }
    local sprites = {}
    local scripts = {}
    local meshes = {}
    for _, data in ipairs(records) do
        local parent = lookup[data.parent]
        local obj = setmetatable(
            { Parent = parent, ClassName = data.type, Name = data.name, _children = {} },
            meta
        )
        table.insert(parent._children, obj)
        instances[obj] = true
        lookup[data.id] = obj
        if data.type == "SpriteBillboard" then
            table.insert(sprites, obj)
        end
        if data.type == "MeshEntity" then
            table.insert(meshes, obj)
        end
        if data.type == "Script" then
            local root = obj
            while root.Parent ~= game do
                root = root.Parent
            end
            assert(root.ClassName == "Workspace", "Scripts belong in Workspace")
            table.insert(scripts, { id = data.id, object = obj, source = data.source })
        end
    end
    for _, data in ipairs(records) do
        local obj = lookup[data.id]
        for key, value in pairs(data.properties) do
            if key ~= "SourceId" and key ~= "Id" then
                assert(rawget(obj, key) == nil and not instance[key], "Reserved property: " .. key)
                if not (data.type == "ObjectValue" and key == "Value" and value == "@0") then
                    obj[key] = property(value, lookup)
                end
            end
        end
    end
    assert(
        game.Workspace and game.Workspace.Camera and game.Lighting and game.Lighting.Darkness,
        "A scene needs Workspace.Camera and Lighting.Darkness"
    )
    return game, sprites, scripts, meshes, lookup, bindValues, property, factory, instances
end
return tree, Vector3, dimensions
