-- SCRIPT_CAV_SPIDER bends the moving sound with the live entity timer.
local spider = script.Parent
local timer = 0
local bend = nil
local function reset()
    timer = 0
    bend = nil
    script.Steps:Stop()
end
workspace.LiveEntities:TrackMesh(script, function()
    local sine = math.floor(math.sin(timer * script.PitchStep.Value * math.pi / 2048) * 4096 + 0.5)
    local pitch = script.MidPitch.Value - math.floor(sine / script.PitchDivisor.Value)
    bend = (
        math.max(script.MinPitch.Value, math.min(script.MaxPitch.Value, pitch)) - script.MidPitch.Value
    ) / 64
    timer = timer + 1
end, reset)
game.SoundUpdate:connect(function()
    if bend and spider.Parent then
        script.Steps:Follow(game.Players.Player1.Character, spider.Position, bend)
    end
end)
