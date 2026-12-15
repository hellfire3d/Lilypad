-- ent_org.c OrgCollideEntityWithPathEntities and ENTSTROrgUpdateBeaver.
local beaver = script.Parent
local player = game.Players.Player1
-- The original path entity list spans the whole map, across folders.
local entities = {}
for _, item in ipairs(workspace:GetDescendants()) do
    if item.ClassName == "MeshEntity" and item ~= beaver then
        entities[#entities + 1] = item
    end
end
local V = Vector3.new
local state
local leader
local timer
local depth
local start
local tint = beaver.Tint
local ambient = beaver.Ambient
local override = beaver.OverrideAmbient

local function waitForLog()
    start = beaver.Position
    state = "Waiting"
    leader = nil
    timer = 0
    depth = 0
    beaver.Tint = tint
    beaver.Ambient = ambient
    beaver.OverrideAmbient = override
end
local function reset()
    waitForLog()
    beaver.Visible = false
end
reset()
beaver.Reset:connect(reset)
local function rewind()
    beaver:ResetMotion()
    -- WAITING_FIRSTLOG hides the model on the following tick.
    waitForLog()
end

local function overlap()
    for _, other in ipairs(entities) do
        if beaver.Path and other.Parent and other.Path == beaver.Path and other.RadiusSquared then
            local d = beaver.Position - (other.PathPosition or other.Position)
            if
                d.X * d.X + d.Y * d.Y + d.Z * d.Z
                < script.RadiusPaddingSquared.Value + other.RadiusSquared
            then
                return other
            end
        end
    end
end

local function swim()
    beaver.Visible = true
    if
        not leader.Parent or (script.UseMapGroups.Value and not workspace.LiveEntities:IsLive(leader))
    then
        rewind()
        return
    end
    if overlap() ~= leader then
        return
    end
    if player.Motion.support == leader then
        local d = player.Character.Position - beaver.Position
        if d.X * d.X + d.Y * d.Y + d.Z * d.Z < script.BiteDistance.Value ^ 2 then
            beaver:Play(script.BiteAction.Value, false)
            player:Die(script.BiteDeath.Value)
            state = "Biting"
            timer = script.BiteTicks.Value
            return
        end
    end
    state = "Diving"
    timer = script.DiveTicks.Value
    depth = 0
end

game.Tick:connect(function()
    if not beaver.Parent then
        return
    end
    if state == "Waiting" then
        -- The runner has advanced once but the live matrix stays at spawn
        -- until ENTSTRUpdateMovingMOF is called in the swimming state.
        beaver.Position = start
        beaver.Visible = false
        beaver.RunnerActive = false
        leader = overlap()
        if leader then
            state = "Passing"
        end
    elseif state == "Passing" then
        if not overlap() then
            state = "Gap"
            timer = script.GapTicks.Value
        end
    elseif state == "Gap" then
        if timer > 0 then
            timer = timer - 1
            local other = overlap()
            if other and other ~= leader then
                state = "Waiting"
            end
        else
            state = "Swimming"
            beaver.RunnerActive = true
            beaver:Play(script.SwimAction.Value)
            script.Splash:PlayAt(player.Character, beaver.Position)
        end
    elseif state == "Swimming" then
        swim()
    elseif state == "Biting" then
        timer = timer - 1
        if timer <= 0 then
            rewind()
        end
    elseif state == "Diving" then
        if timer <= 0 then
            rewind()
            return
        end
        timer = timer - 1
        depth = depth + script.DiveSpeed.Value
        beaver.Position = beaver.PathPosition + V(0, depth, 0)
        beaver.Tint = V(math.max(0, 128 - depth), 128 - math.floor(-depth / 2), 128 + depth * 2)
        beaver.OverrideAmbient = true
        beaver.Ambient = script.DiveAmbient.Value
    end
end)
