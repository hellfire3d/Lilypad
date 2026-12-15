local tree, Vector3, dimensions, records, playing, data, paths, world, gui, guiLayout, width, height,
    rotations, grid, vertices, faces, geometry, query, animation, collision, primitives, uv, sound, camera,
    emit, arrival, request, progress, save, session =
    ...
local rotation = rotations(Vector3)
local game, sprites, scripts, meshes, lookup, values, property, factory, instances = tree(records)
local currentView = camera(game, Vector3)
local syncSounds = sound(lookup, emit, Vector3, game)
local uvOffsets, advanceUV, previewUV, advanceMeshImages, advanceSprites, advanceImage, initializeSprite =
    uv(lookup, meshes, sprites, Vector3)
local newInstance = factory(sprites, initializeSprite)
if not playing then
    for i, record in ipairs(records) do
        lookup[record.id]._editorIndex = i
    end
end
local stacks = grid(game.Workspace, Vector3, rotation, vertices, faces)
local vertexOffsets = playing and geometry(game.Workspace, Vector3, vertices, faces) or {}
game.Lighting.Ambient = game.Lighting.Ambient or Vector3.new(256, 256, 256)
game.Lighting.LightColor = game.Lighting.LightColor or Vector3.new(0, 0, 0)
game.Lighting.LightDirection = game.Lighting.LightDirection or Vector3.new(0, 0, 0)
local keys = {}
local pending = {}
local tick = 0

-- Each script has a distinct environment even when names and source match.
local origins = setmetatable({}, { __mode = "k" })
local faultTag = {}
local function failure(thread, reason)
    if type(reason) == "table" and rawget(reason, faultTag) then
        -- A nested signal already identified the failing callback.
        reason.message = debug.traceback(thread, reason.message)
        return reason
    end
    local message = debug.traceback(thread, tostring(reason))
    local level = 0
    while true do
        local frame = debug.getinfo(thread, level, "fl")
        if not frame then
            return message
        end
        local id = frame.func and origins[getfenv(frame.func)]
        if id and frame.currentline > 0 then
            return { [faultTag] = true, script = id, line = frame.currentline, message = message }
        end
        level = level + 1
    end
end

local function resume(thread, ...)
    debug.sethook(thread, function()
        error("Script instruction limit exceeded", 2)
    end, "", 250000)
    local ok, delay = coroutine.resume(thread, ...)
    if not ok then
        error(failure(thread, delay), 0)
    end
    if coroutine.status(thread) == "suspended" then
        table.insert(pending, { at = tick + delay, thread = thread })
    end
end

local function signal()
    local handlers = {}
    local event = {}
    function event:connect(fn)
        assert(type(fn) == "function", "connect expects a callback")
        local connection = { callback = fn }
        function connection:disconnect()
            self.callback = nil
        end
        table.insert(handlers, connection)
        return connection
    end
    function event:fire(...)
        for i = 1, #handlers do
            local fn = handlers[i].callback
            if fn then
                resume(coroutine.create(fn), ...)
            end
        end
    end
    return event
end

function game:CreateSignal()
    return signal()
end
if values then
    values(lookup, Vector3, signal, instances)
end
game.Arrival = arrival or {}
game.Session = session or {}
game.Progress = progress or {}
function game:SaveProgress(changes)
    if type(changes) ~= "table" then
        return false
    end
    local saved = false
    if save then
        saved = save(changes)
        if saved == nil then
            return false
        end
    else
        -- Studio runs in memory. Apply the same numeric record limits.
        local count = 0
        for _ in pairs(self.Progress) do
            count = count + 1
        end
        for key, value in pairs(changes) do
            if
                type(key) ~= "string"
                or #key == 0
                or #key > 128
                or key:find("%z")
                or type(value) ~= "number"
                or value ~= value
                or math.abs(value) == math.huge
            then
                return false
            end
            if self.Progress[key] == nil then
                count = count + 1
            end
        end
        if count > 4096 then
            return false
        end
    end
    for key, value in pairs(changes) do
        self.Progress[key] = value
    end
    return saved
end
function game:LoadLevel(file, values)
    return request and request(file, values or {}) or false
end
game.Tick = signal()
game.KeyPressed = signal()
game.PickupEaten = signal()
game.Landed = signal()
game.Died = signal()
game.Respawned = signal()
game.Jumped = signal()
game.Loaded = signal()
game.SoundUpdate = signal()
game.PostSimulation = signal()
game.Ribbons = {}
local quads = {}
function game:DrawQuad(q)
    assert(q[1] and q[2] and q[3], "DrawQuad needs three or four corners in strip order")
    local blend = q.Blend or "Opaque"
    assert(
        blend == "Opaque"
            or blend == "Add"
            or blend == "Subtract"
            or blend == "Average"
            or blend == "QuarterAdd",
        "Invalid quad blend"
    )
    local white = q.Image and 128 or 255
    local color = q.Color or Vector3.new(white, white, white)
    quads[#quads + 1] = {
        q[1],
        q[2],
        q[3],
        q[4] or q[3],
        Image = q.Image,
        Color = color,
        EndColor = q.EndColor or color,
        UV = q.UV,
        Foreground = q.Foreground,
        ScreenOrigin = q.ScreenOrigin,
        Blend = blend,
        DepthOffset = q.DepthOffset or 0,
        Ground = q.Ground,
        ImageTick = q.ImageTick or -1,
        V0 = q.V0 or 0,
        V1 = q.V1 or 1,
        Owner = q.Owner,
        Section = q.Section or 0,
    }
end
local animate = animation(meshes, Vector3.new, signal, query)
local advance, preview, previewRiders =
    world(game, meshes, Vector3, signal, paths, data, rotation, stacks, animate, sprites)
local shapes = primitives(Vector3)
local capture, guide = collision(game, meshes, signal, Vector3.new, shapes)
local layout, click, activate, advanceGui, resizeGui =
    gui(game, Vector3, signal, advanceImage, instances, guiLayout, dimensions, width, height)
local function typeof(value)
    if instances[value] then
        return "Instance"
    end
    if type(value) == "table" and rawget(value, "Z") and rawget(value, "X") and rawget(value, "Y") then
        return "Vector3"
    end
    return dimensions.typeof(value)
end
function game:IsKeyDown(name)
    return keys[name] or false
end
local function wait(n)
    return coroutine.yield(math.max(1, math.floor(n or 1)))
end
math.randomseed(1)
if playing then
    for _, item in ipairs(scripts) do
        if item.object.Enabled ~= false then
            local code = item.source
            assert(code:byte(1) ~= 27, "Expected Lua source")
            local fn = assert(loadstring(code, "@" .. item.object.Name))
            local env = {
                game = game,
                workspace = game.Workspace,
                script = item.object,
                Vector3 = Vector3,
                Vector2 = dimensions.Vector2,
                UDim = dimensions.UDim,
                UDim2 = dimensions.UDim2,
                typeof = typeof,
                Instance = { new = newInstance },
                wait = wait,
                print = print,
                ipairs = ipairs,
                next = next,
                pairs = pairs,
                math = math,
                string = string,
                table = table,
                type = type,
                tonumber = tonumber,
                tostring = tostring,
                assert = assert,
                error = error,
                unpack = unpack,
            }
            origins[env] = item.id
            setfenv(fn, env)
            resume(coroutine.create(fn))
        end
    end
    game.Loaded:fire()
end

if playing then
    capture()
end
local function step()
    tick = tick + 1
    quads = {}
    -- MRSNDUpdateSound samples the last completed transforms before
    -- GameUpdateLogic advances any path runners or the player.
    game.SoundUpdate:fire(tick)
    advance()
    advanceSprites()
    advanceGui(tick)
    local queue = pending
    pending = {}
    for _, job in ipairs(queue) do
        if job.at <= tick then
            resume(job.thread)
        else
            table.insert(pending, job)
        end
    end
    game.Tick:fire(tick)
    -- MRUpdateMeshesAnimatedPolys precedes CreateMapGroups.
    advanceMeshImages()
    game.PostSimulation:fire(tick)
    advanceUV()
    capture()
end

local function key(name, down)
    if down and activate(name) then
        return
    end
    keys[name] = down
    if down then
        game.KeyPressed:fire(name)
    end
end

local function snapshot()
    for _, item in ipairs(meshes) do
        rotation.update(item)
    end
    local visible = {}
    for _, item in ipairs(sprites) do
        if item.Parent and item.Visible and (item.Image ~= "" or item.Glow ~= "") then
            table.insert(visible, item)
        end
    end
    local light = game.Lighting.Darkness
    local r = light.OuterRadiusSquared or (light.MaxRadius * 256) ^ 2
    return {
        camera = game.Workspace.Camera,
        lighting = game.Lighting,
        sprites = visible,
        uvOffsets = uvOffsets,
        meshes = meshes,
        ribbons = game.Ribbons,
        quads = quads,
        gui = layout(),
        vertexOffsets = vertexOffsets,
        cameraCut = game.Workspace.Camera.Cut or 0,
        view = currentView(),
        darkness = light.Enabled,
        target = light.Target.Position,
        outer = r,
        inner = light.InnerRadiusSquared or math.max(1, r - 0x100000),
        tick = tick,
    }
end
local function routes(edits)
    local lines = {}
    if edits then
        -- Sample isolated copies with the same evaluator as the saved path.
        local changes = {}
        for id, fields in pairs(edits) do
            local segment = { ClassName = lookup[id].ClassName }
            for key, value in pairs(fields) do
                segment[key] = property(value, lookup)
            end
            lines[id] = preview(segment)
            changes[lookup[id]] = segment
        end
        return lines, previewRiders(changes)
    end
    for id, item in pairs(lookup) do
        if item.Parent and item.Parent.ClassName == "Path" then
            lines[id] = preview(item)
        elseif item.ClassName == "SpriteBillboard" and item.Path then
            lines[id] = { item.Position }
        elseif
            item.ClassName == "MeshEntity"
            or shapes.types[item.ClassName]
            or item.ClassName == "CollisionPoint"
            or item.ClassName == "FormSquare"
        then
            lines[id] = guide(item)
        end
    end
    return lines
end
return {
    step = step,
    key = key,
    snapshot = snapshot,
    click = click,
    resizeGui = resizeGui,
    routes = routes,
    syncSounds = syncSounds,
    previewUV = previewUV,
    session = game.Session,
    lookup = lookup,
    origins = origins,
}
