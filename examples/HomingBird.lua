-- ENTSCR_HOME_IN_ON_FROG_command, using the range and velocity from the MAP.
local bird = script.Parent
local player = game.Players.Player1
local V = Vector3.new
local floor = math.floor
game.Tick:connect(function()
    if player.State ~= "Playing" then
        return
    end
    local target = player.Character.Position
    local d = target - bird.Position
    local distance = Vector3.lengthInt(d)
    if distance >= script.Radius.Value then
        return
    end
    if distance <= 4 then
        bird.Position = target + V(0, 10, 0)
        return
    end
    local z = Vector3.normal4096(d)
    local x = Vector3.normal4096(V(z.Z, 0, -z.X))
    bird:SetAxes(x, Vector3.cross4096(z, x), z)
    local step = z * floor(script.Speed.Value / 256)
    bird.Position = bird.Position + V(floor(step.X / 4096), floor(step.Y / 4096), floor(step.Z / 4096))
end)
