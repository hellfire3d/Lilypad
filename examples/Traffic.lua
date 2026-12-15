-- COLLIDE.C ReactFrogWithCollPrim, arcade traffic reaction.
local car = script.Parent
car.Touched:connect(function(player, point, box, contact, square)
    if player.State ~= "Playing" then
        return
    end
    if box then
        if box.Reaction ~= "Deadly" then
            return
        end
    else
        if not square or math.floor(square.Flags / 4) % 2 == 0 then
            return
        end
        player:Die(car.DeathAnimation)
    end
    wait(1)
    script.Impact:Play()
end)

-- script_sub_car_blue. RESTART jumps to the car script after a horn.
local frog = game.Players.Player1.Character
local timer = 0
local started = false
local audible = false
local offset = 0
local function reset()
    timer = 0
    started = false
    audible = false
    offset = 0
    if script.Engine then
        script.Engine:Stop()
    end
end
-- ENTSCR_PITCH_BEND_MOVING_SOUND only bends a voice that already exists.
local function pitch(tick)
    local bend = script.PitchBend
    local phase = tick * 2 ^ bend.SpeedShift.Value % 4096
    local sine = math.floor(math.sin(phase * math.pi / 2048) * 4096 + 0.5)
    local value = bend.Center.Value - math.floor(sine / 2 ^ bend.RangeShift.Value)
    return (math.max(bend.Minimum.Value, math.min(bend.Maximum.Value, value)) - 64) / 64
end
workspace.LiveEntities:TrackMesh(script, function()
    if timer == 0 then
        local chance = script.HornChance.Value
        while workspace.Random:OneIn(chance) do
            local d = frog.Position
                - car.Position
                - car:WorldVector(script.HornOffset.Value * car.Scale)
            -- PLAY_SOUND_DISTANCE applies a second square root to MR_SVEC_MOD.
            if Vector3.lengthInt(d) < script.HornThreshold.Value ^ 2 then
                script.Horn:Play()
            end
            if chance == 1 then
                break
            end
        end
    end
    if timer >= script.WaitTicks.Value then
        if script.Engine then
            started = true
            if audible and script.PitchBend then
                offset = pitch(timer)
                script.Engine:SetPitchBend(offset)
            end
        end
        timer = 0
    else
        timer = timer + 1
    end
end, reset)
game.SoundUpdate:connect(function()
    if started and car.Parent then
        audible = script.Engine:Follow(frog, car.Position, offset)
        if not audible then
            offset = 0
        end
    end
end)
