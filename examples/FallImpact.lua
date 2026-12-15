-- FROG.C FrogReactToFallDistance on safe ground and platform forms.
local player = game.Players.Player1
local m = player.Motion
assert(
    script.SafeFallHeight.Value >= 0 and script.StunFallHeight.Value >= script.SafeFallHeight.Value,
    "StunFallHeight must be at least SafeFallHeight"
)
assert(
    script.StunTicks.Value >= 1 and script.StunTicks.Value == math.floor(script.StunTicks.Value),
    "StunTicks must be a positive whole number"
)

function m:impact(distance, soft)
    if soft or distance <= script.SafeFallHeight.Value then
        player.AnimationRequested:fire("Pant")
    elseif distance <= script.StunFallHeight.Value then
        self.stun = script.StunTicks.Value
        script.Stunned:Play()
        player.AnimationRequested:fire("Crash")
        local camera = workspace.Camera
        if camera.Shake then
            camera:Shake(script.ShakeAmplitude.Value, self.stun, script.ShakeFrequency.Value)
        end
    else
        player:Die("Squished")
    end
end
