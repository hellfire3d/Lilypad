-- FrogModeControlStationary reads one command per stationary poll.
-- U R D L = directions, S = super jump, T = tongue, < > = turn, . = idle.
-- Duration counts simulation ticks, including time spent airborne.
local commands = ([[
$INPUTS
]]):gsub("%s", "")
assert(
    script.Duration.Value > 0 and script.Duration.Value == math.floor(script.Duration.Value),
    "Duration must be a positive whole number"
)
local player = game.Players.Player1
local keys = { U = 0, R = 1, D = 2, L = 3, S = 4 }
local turns = { ["<"] = -1, [">"] = 1 }
local controller = script.Controller.Value
local spawn = controller.Spawn.Value
local intro = controller.IntroEnabled.Value
controller.Spawn.Value = script.Spawn.Value
controller.IntroEnabled.Value = false
player.IsDemo = true
local cursor = 0
function player:ReadCommand()
    cursor = cursor + 1
    local c = commands:sub(cursor, cursor)
    assert(c == "" or c == "." or keys[c] or turns[c] or c == "T", "Invalid command at " .. cursor)
    return keys[c], turns[c], c == "T"
end

-- Hand control back at the end. A demo session never awards campaign progress.
game.PostSimulation:connect(function(tick)
    if tick == script.Duration.Value then
        controller.Spawn.Value = spawn
        controller.IntroEnabled.Value = intro
        player.ReadCommand = nil
    end
end)
