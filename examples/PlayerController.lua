-- ControlFrog runs before MoveFrog. CameraController runs after collisions.
local player = game.Players.Player1
local frog = player.Character
local m = player.Motion
local bindings =
    { [0] = { "Up", "W" }, { "Right", "D" }, { "Down", "S" }, { "Left", "A" }, { "Space" } }
local pressed
local buffered
local waiting
local function held(key)
    local names = bindings[key]
    return game:IsKeyDown(names[1]) or (names[2] and game:IsKeyDown(names[2]))
end
local function edge()
    for key = 0, 4 do
        local names = bindings[key]
        if pressed[names[1]] or pressed[names[2]] then
            return key
        end
    end
end

local function reset(slow)
    pressed = {}
    buffered = nil
    waiting = true
    player.StartTimer = slow and script.StartTicks.Value or script.RespawnTicks.Value
    player.IdleTicks = 0
    m:reset(script.Spawn.Value, slow)
end
reset(script.IntroEnabled.Value)
game.Respawned:connect(function(_, reason)
    reset(reason == "Restart" and script.IntroEnabled.Value)
end)
game.KeyPressed:connect(function(key)
    pressed[key] = true
end)
-- MRVBlankCallback advances twice per NTSC game tick (OPTIONS.C VSync(2)).
local vblanks = workspace.VBlankPhase or 0
game.Jumped:connect(function(who, high)
    if who ~= player then
        return
    end
    if high then
        script.SuperHop:Play()
        player.HelpRequested:fire("SuperHop")
    else
        script.Hop:Play(vblanks % 4)
    end
end)

-- FROG.C, FrogModeControlJumping and FrogModeControlStationary.
-- One buffered press, consumed only if the button is still down.
local function control()
    local view = player.View
    if waiting then
        waiting = view.timer ~= 0 or view.twist ~= 0
        return
    end
    if m.stun > 0 or m.bounce or m.spring or m.roll then
        return
    end
    -- FroguserSlippingLandGridControl calls the stationary controller.
    if player.ReadCommand and (m.jump or m.freeSlide) then
        return
    end
    if m.freeSlide then
        for key = 0, 3 do
            if held(key) then
                m:steer(key)
                return
            end
        end
        if player.Tongue and pressed[player.Tongue.Key.Value] then
            player:Lick()
        end
        return
    end
    local key = edge()
    if m.jump then
        if player.Tongue and pressed[player.Tongue.Key.Value] and m.jump.mode ~= "Bounce" then
            player:Lick()
        end
        if key and not buffered and m.jump.mode ~= "Bounce" then
            buffered = key == 4 and 4 or (key - view.quarter) % 4
        end
        return
    end
    player.IdleTicks = player.IdleTicks + 1
    local turn
    local lick
    if player.ReadCommand then
        key, turn, lick = player:ReadCommand()
    elseif buffered and held(buffered) then
        key = buffered
        m.perfect = m.perfect + 1
    else
        m.perfect = math.max(0, m.perfect - 1)
        if player.PowerUps.AutoHop then
            for k = 0, 3 do
                if held(k) then
                    key = k
                    break
                end
            end
        end
        if (not key or key == 4) and (pressed.E or pressed.Q) then
            turn = pressed.E and 1 or -1
        end
        -- Stationary control combines the tongue and super-jump bits.
        -- A directional press replaces both bits before the tongue check.
        lick = (not key or key == 4) and player.Tongue and pressed[player.Tongue.Key.Value]
    end
    buffered = nil
    if turn and view:turn(turn) then
        waiting = not m.slide
        return
    end
    if lick and player.Tongue then
        player:Lick()
    end
    if key then
        player.IdleTicks = 0
        local high = key == 4
        if high then
            key = (m.dir - (m.support and m.angle or view.quarter)) % 4
        end
        m:beginHop(key, high)
    end
end

game.Tick:connect(function(tick)
    vblanks = (workspace.VBlankPhase or 0) + 2 * tick
    if player.State ~= "Playing" then
        if player.State ~= "GameOver" then
            m:finishMove()
        end
        return
    end
    if player.Time > 0 and not player.IntroActive and (waiting or player.StartTimer == 0) then
        control()
    end
    pressed = {}
    m:move()
    player.View:locate(frog.Position)
    if player.State == "Playing" and not m.bounce and (not waiting or player.View.twist ~= 0) then
        m:collide()
    end
end)
