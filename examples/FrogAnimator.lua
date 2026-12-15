-- froganim.c FrogAnimScripts, FrogRequestAnimation and UpdateFrogAnimationScripts.
local player = game.Players.Player1
local frog = script.Parent
local looks = { "LookLeft", "LookRight", "LookUp", "LookDown" }
local pant = { Pant = true, Pant2 = true }
local queue = { Pant = true, Pant2 = true, Wait1 = true, Phew = true }
for _, name in ipairs(looks) do
    queue[name] = true
end
local locked = { Squished = true, Timeout = true, Drown = true, Bitten = true, Flop = true, Pop = true }
local repeatClip =
    { Pant = true, Pant2 = true, Falling = true, Freefall = true, Struggle = true, RollRepeating = true }
local timing = script.Timing
local actions = script.Actions
local delay = { Falling = timing.FallingDelay, Freefall = timing.FreefallDelay }
local current
local previous
local pending
local remaining
local starting
local lastCel
local glances = 0

local function selectClip(name)
    current = name
    remaining = delay[name] and delay[name].Value or 0
    starting = true
end

local function reset()
    previous = nil
    pending = nil
    lastCel = false
    selectClip("Pant")
end
reset()
game.Respawned:connect(reset)

local function request(name)
    if locked[current] then
        return
    end
    if pant[current] then
        previous = current
    end
    if queue[name] then
        if remaining > 0 and not starting then
            selectClip(name)
        else
            pending = name
        end
    elseif name == "SlipLeft" or name == "SlipRight" then
        if current == "Pant" then
            pending = name
        end
    else
        selectClip(name)
        pending = nil
    end
end
player.AnimationRequested:connect(request)

local function idle()
    local threshold = timing.IdleDelay.Value
    if threshold <= 0 or player.IdleTicks < threshold then
        return
    end
    local name = looks[1 + workspace.Random:Next() % 4]
    -- Jungle and Volcano replace every fifth glance with Phew.
    glances = glances + 1
    local interval = timing.PhewInterval.Value
    if interval > 0 and glances >= interval then
        name = "Phew"
        glances = 0
    end
    request(name)
    player.IdleTicks = 0
end

local function start()
    local key = current == "RollRepeating" and "Roll" or current
    local binding = actions:FindFirstChild(key .. "Action")
    frog:Play(binding and binding.Value or key, repeatClip[current] == true)
end

-- The PSX script observes the last rendered cel before MRAnimUpdateEnvironments.
-- Lilypad advances meshes before movement, so retain that boundary for one tick.
game.Tick:connect(function()
    if starting then
        starting = false
        if remaining <= 0 then
            start()
        end
    elseif remaining > 0 then
        remaining = remaining - 1
        if remaining <= 0 then
            start()
        end
    elseif
        lastCel
        and previous
        and not pending
        and not repeatClip[current]
        and not locked[current]
        and current ~= "Ouch"
        and current ~= "Mown"
    then
        selectClip(previous)
        previous = nil
        starting = false
        start()
    end
    if pant[current] then
        idle()
    end
    -- UpdateFrogAnimationScripts reruns a queued script against the same
    -- cel. Entering Pant can already satisfy its no-input condition.
    while lastCel and pending do
        selectClip(pending)
        pending = nil
        starting = false
        start()
        if pant[current] then
            idle()
        end
    end
    local length = frog:GetAnimationLength()
    lastCel = frog.AnimationTick % length == length - 1
end)
