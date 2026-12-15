-- ent_sub.c ENTSTRSubUpdateLawnmower consumes the preceding tick's hit.
local mower = script.Parent
local player = game.Players.Player1
local state = "Mowing"
local hit = nil
local blade = nil
local started = false
local function remember()
    return {
        position = mower.Position + mower:WorldVector(script.BladeOffset.Value * mower.Scale),
        x = mower.AxisX,
        y = mower.AxisY,
        z = mower.AxisZ,
    }
end
local function reset()
    state = "Mowing"
    hit = nil
    blade = nil
    started = false
    script.Engine:Stop()
end
game.Died:connect(function(who, reason, cause)
    if cause == mower and state == "Mowing" then
        hit = who.Character
    end
end)
workspace.LiveEntities:TrackMesh(script, function()
    if state == "Mowing" then
        started = true
        if hit then
            state = "Chopping"
            blade = remember()
            script.Chop:Play()
        end
    elseif state == "Chopping" then
        hit:Teleport(blade.position)
        hit:SetAxes(blade.x, blade.y, blade.z)
        state = "Done"
        hit = nil
        blade = nil
    end
end, reset)
-- PlayMovingSound attaches once and continues through the chopping state.
game.SoundUpdate:connect(function()
    if started and mower.Parent then
        script.Engine:Follow(player.Character, mower.Position)
    end
end)
