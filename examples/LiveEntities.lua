-- ENTITY.C links moving entities at the head of each group. MAPDISP.C
-- visits groups in row order and prepends newly created live entities.
-- Keep the path runners independent of their live script instances.
local player = game.Players.Player1
local records = {}
local live = {}
local entering = {}
-- EFFECTS.C marks the swallowed entity hidden. Leaving a camera group
-- must not recreate a collected butterfly on its next pass.
local collected = {}
local trackedMeshes = {}
game.PickupEaten:connect(function(item, mouth)
    if not trackedMeshes[item] then
        return
    end
    collected[item] = true
    -- The last tongue section is drawn at the mouth before the live
    -- entity is retired on the next update.
    if mouth then
        item.Position = mouth
        item.Visible = true
    end
end)
game.Respawned:connect(function(_, reason)
    if reason == "Restart" then
        collected = {}
    end
end)

-- Immortal passengers can depend on an ordinary moving platform that
-- has no script of its own. LinkEntities ran before this tick's path step.
function script:IsLive(item)
    if not item or not item.Parent then
        return false
    end
    if not player.InMapView or player.Motion.support == item then
        return true
    end
    return player:InMapView(item.PreviousPathPosition or item.Position)
end

local function usesGroups(record)
    local owner = record.groups
    if owner.ClassName == "Script" then
        return owner.UseMapGroups.Value
    end
    return owner.UseMapGroups
end

local function track(item, controller, update, reset, create, effect)
    local record =
        { item = item, controller = controller, order = #records + 1, reset = reset, create = create }
    -- The mesh and its attached effects normally share one visibility
    -- setting. Keep explicit per-controller overrides in older levels.
    record.groups = controller.UseMapGroups == nil and item or controller
    record.effect = effect
    if update then
        record.update = game:CreateSignal()
        record.update:connect(update)
    end
    records[record.order] = record
    if item.Reset then
        item.Reset:connect(function(reason)
            reset()
            -- ResetEntities kills ordinary live instances. Only the new
            -- camera's visible groups may recreate them after movement.
            if reason and usesGroups(record) and player.MapViewGroup then
                record.active = false
            elseif record.active and create then
                create()
            end
        end)
    end
    if not usesGroups(record) or not player.MapViewGroup then
        record.active = true
        live[#live + 1] = record
        if create then
            create()
        end
    end
end

function script:Track(controller, update, reset, create)
    track(controller.Parent, controller, update, reset, create, false)
end

-- A moving form retains its path runner while it has no LIVE_ENTITY.
-- Visible gates both drawing and contact. DisplayMesh only gates drawing.
function script:TrackMesh(controller, update, reset, create)
    local item = controller.ClassName == "MeshEntity" and controller or controller.Parent
    trackedMeshes[item] = true
    local visible = item.Visible
    local firstTick = item.AnimationTick
    local firstImage = item.ImageTick
    item.Visible = false
    local function leave()
        if reset then
            reset()
        end
        item.Visible = false
    end
    local function enter()
        item.Visible = visible
        item.AnimationTick = firstTick
        item.ImageTick = firstImage
        if item.Path and item.ProjectOnLand then
            item:BeginPathPose()
        end
        if create then
            create()
        end
    end
    track(item, controller, update, leave, enter, false)
end

function script:TrackEffect(controller, update, reset)
    track(controller.Parent, controller, update, reset, nil, true)
end

-- Scenery and passive movers have no script. Respect explicit registrations
-- first so a mesh can later acquire behavior without being linked twice.
game.Loaded:connect(function()
    local registered = {}
    for _, record in ipairs(records) do
        registered[record.item] = true
    end
    for _, item in ipairs(workspace:GetDescendants()) do
        if item.ClassName == "MeshEntity" and item.UseMapGroups and not registered[item] then
            script:TrackMesh(item)
        end
    end
end)

local function creationOrder(a, b)
    if a.group ~= b.group then
        return a.group < b.group
    end
    -- Moving entities are prepended to the static list on every tick.
    local movingA = not a.item.StaticGroup
    local movingB = not b.item.StaticGroup
    if movingA ~= movingB then
        return movingA
    end
    return a.order > b.order
end

game.Tick:connect(function(tick)
    -- A runner advances before a flagged live instance is removed.
    local n = 0
    for _, r in ipairs(live) do
        r.closing = r.retire and player.Motion.support ~= r.item
        if
            not r.active
            or (r.closing and not r.effect)
            or not r.item.Parent
            or not r.controller.Parent
        then
            if r.active then
                r.reset()
            end
            r.active = false
        else
            n = n + 1
            live[n] = r
        end
    end
    for i = #live, n + 1, -1 do
        live[i] = nil
    end
    for i = n, 1, -1 do
        local r = live[i]
        if r.active and r.update and not r.effect then
            r.update:fire(tick)
        end
    end
end)

function script:UpdateObjects(tick)
    for i = #live, 1, -1 do
        local r = live[i]
        if r.active and r.effect then
            -- MR_OBJ_DESTROY_BY_DISPLAY leaves one final movement pass.
            r.update:fire(tick, r.closing)
            if r.closing then
                r.active = false
                r.reset()
                table.remove(live, i)
            end
        end
    end
end

-- Project the current view first. Creation can stop a runner before the
-- next tick, even though its first script update happens on that tick.
game.PostSimulation:connect(function()
    -- A restart may also be requested during Tick, after the live pass.
    for i = #live, 1, -1 do
        if not live[i].active then
            table.remove(live, i)
        end
    end
    for _, r in ipairs(records) do
        local item = r.item
        local group
        if item.Parent and r.controller.Parent and not collected[item] then
            if not usesGroups(r) or not player.MapViewGroup then
                group = 0
            else
                group = player:MapViewGroup(item.PathPosition or item.Position)
            end
        end
        r.retire = not group
        if group and not r.active then
            r.group = group
            entering[#entering + 1] = r
        end
    end
    local n = #live
    table.sort(entering, creationOrder)
    for i, r in ipairs(entering) do
        r.active = true
        if r.create then
            r.create()
        end
        live[n + i] = r
        entering[i] = nil
    end
end)
