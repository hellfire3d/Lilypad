-- tempopt.c GameOverStartup / GameOverUpdate, NTSC single player.
local player = game.Players.Player1
local panel = script.Target.Value
local muted = {}
local remaining
local confirm

local function start()
    remaining = script.Duration.Value + script.PreDelay.Value
    panel.Enabled = true
    panel.Title.Color = Vector3.new(0, 0, 0)
    panel.Fade.Color = Vector3.new(0, 0, 0)
    for _, sound in ipairs(workspace:GetDescendants()) do
        if sound.ClassName == "Sound" and sound.Parent ~= script and sound.Enabled ~= false then
            sound:Stop()
            sound.Enabled = false
            muted[#muted + 1] = sound
        end
    end
    script.Track:Play()
end

player.Restarted:connect(function()
    if not remaining then
        return
    end
    panel.Enabled = false
    script.Track:Stop()
    for _, sound in ipairs(muted) do
        sound.Enabled = true
    end
    muted = {}
    remaining = nil
    confirm = nil
end)

panel.Title.Activated:connect(function()
    confirm = true
end)

game.Tick:connect(function()
    if player.State ~= "GameOver" then
        return
    end
    if not remaining then
        start()
        return
    end
    if remaining <= 0 then
        if
            script.NextLevel.Value ~= "" and game:LoadLevel(
                script.NextLevel.Value,
                { Score = player.Score }
            )
        then
            return
        end
        player:Restart()
        return
    end
    remaining = remaining - 1
    local fade = math.max(1, script.FadeTicks.Value)
    local elapsed = script.Duration.Value + fade - remaining
    if elapsed > 0 then
        -- GamePauseAddPrim uses ABR 2. The title uses half the fade
        -- intensity as a 128-based multiplier on its additive texture.
        local amount = math.min(255, math.floor(elapsed * 255 / fade))
        local tint = math.floor(amount / 2) * 255 / 128
        panel.Fade.Color = Vector3.new(amount, amount, amount)
        panel.Title.Color = Vector3.new(tint, tint, tint)
        if confirm and remaining > 0 and remaining < script.Duration.Value - script.SkipDelay.Value then
            script.Skip:Play()
            remaining = 0
        end
    end
    confirm = false
end)
