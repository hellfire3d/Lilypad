local game, Vector3, signal, advanceImage, instances, guiLayout, dimensions, width, height = ...
local rectangle, attach, resize = guiLayout(game.Workspace.Camera, dimensions, Vector3, width, height)
local root = game.StarterGui
local white = Vector3.new(255, 255, 255)
local controls =
    { Frame = true, TextLabel = true, TextButton = true, ImageLabel = true, ImageButton = true }

-- Keep clocks out of the editable tree. A clone starts at its source's
-- current tick and can then seek or play independently.
local clocks = setmetatable({}, { __mode = "k" })
local function track(obj)
    if obj.ClassName == "ImageLabel" or obj.ClassName == "ImageButton" then
        clocks[obj] = {}
        if obj.ImageStep ~= nil and obj.ImageTick == nil then
            obj.ImageTick = 0
        end
    end
end
local function advance(tick)
    for obj, clock in pairs(clocks) do
        if obj.Parent and obj.ImageStep ~= nil then
            if obj.ImageTick == nil then
                obj.ImageTick = tick - 1
            end
            advanceImage(obj, clock)
        else
            clock.last = nil
        end
    end
end

local function clone(source, parent)
    assert(parent.ClassName == "ScreenGui" or controls[parent.ClassName], "Expected GUI parent")
    local copy = setmetatable({ Parent = parent, _children = {} }, getmetatable(source))
    instances[copy] = true
    for key, value in pairs(source) do
        if key ~= "Parent" and key ~= "_children" and key ~= "Activated" and key ~= "Absolute" then
            if type(value) == "table" and value.X and value.Y and value.Z then
                value = Vector3.new(value.X, value.Y, value.Z)
            end
            copy[key] = value
        end
    end
    if source.Activated then
        copy.Activated = signal()
    end
    track(copy)
    for _, child in ipairs(source._children) do
        if controls[child.ClassName] then
            clone(child, copy)
        end
    end
    table.insert(parent._children, copy)
    return copy
end
local function bind(parent)
    for _, child in ipairs(parent._children) do
        track(child)
        if controls[child.ClassName] or child.ClassName == "ScreenGui" then
            attach(child)
        end
        if controls[child.ClassName] then
            child.Clone = clone
        end
        if child.ClassName == "TextButton" or child.ClassName == "ImageButton" then
            child.Activated = signal()
        end
        bind(child)
    end
end
if root then
    bind(root)
end

local function layout()
    local visible = {}
    local function visit(parent, bounds)
        for _, obj in ipairs(parent._children) do
            if obj.Visible ~= false and obj.Enabled ~= false then
                if controls[obj.ClassName] then
                    local box = rectangle(obj, bounds)
                    obj.Opacity = obj.Opacity or 1
                    obj.Color = obj.Color or white
                    visible[#visible + 1] = setmetatable(box, { __index = obj })
                    visit(obj, box)
                elseif obj.ClassName == "ScreenGui" then
                    visit(obj, rectangle(obj))
                end
            end
        end
    end
    if root then
        visit(root)
    end
    return visible
end
local function dispatch(test)
    local items = layout()
    for i = #items, 1, -1 do
        local button = items[i]
        if button.Activated and test(button) then
            button.Activated:fire()
            return true
        end
    end
end
local function click(x, y)
    dispatch(function(b)
        local p = b.AbsolutePosition
        local size = b.AbsoluteSize
        return x >= p.X and x < p.X + size.X and y >= p.Y and y < p.Y + size.Y
    end)
end
local function key(name)
    if not root then
        return
    end
    return dispatch(function(b)
        return b.Key == name
    end)
end
local function resizeGui(w, h)
    resize(w, h)
    return layout()
end
return layout, click, key, advance, resizeGui
