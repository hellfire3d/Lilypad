-- UpdateSkyLand and RenderSkyLand. Only camera rotation affects the landscape.
local land = script.Parent
local player = game.Players.Player1
local random = game.Workspace.Random
local V = Vector3.new
local floor = math.floor
local position
local velocity
local acceleration
local function reset()
    position = V(0, 0, 0)
    velocity = V(0, 0, 0)
    acceleration = V(0, 0, 0)
end
reset()
land.Reset:connect(function(reason)
    if reason == "Restart" then
        reset()
    end
end)
local function clamp(x)
    return math.max(-0x10000000, math.min(0x10000000, x))
end
game.PostSimulation:connect(function(tick)
    if tick % 128 == 0 then
        local p = player.Motion.integer(position)
        local direction
        if math.abs(p.X) > 0xb00 or math.abs(p.Z) > 0xb00 then
            direction = player.Motion.integer(position * -1)
        else
            local x = random:Next() % 1024
            local z = random:Next() % 1024
            direction = V(x, 0, z)
        end
        acceleration = Vector3.normal4096(direction) * 8
    elseif tick % 256 < 96 then
        velocity = velocity + acceleration
    else
        velocity = V(floor(velocity.X / 32) * 31, 0, floor(velocity.Z / 32) * 31)
    end
    position = V(clamp(position.X + velocity.X), 0, clamp(position.Z + velocity.Z))
    land.Position = player.View.eye + player.Motion.integer(position)
end)
