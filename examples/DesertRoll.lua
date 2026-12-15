-- ENTSTRDesUpdateRollingRock and ENTSTRDesUpdateTumbleWeed.
local item = script.Parent
local angle = 0
local count = 0
local height
local velocity
item.Reset:connect(function()
    angle = 0
    count = 0
end)
game.Tick:connect(function()
    angle = (angle - script.Step.Value) % 4096
    local z = game:RotateY(Vector3.new(0, 0, 4096), angle * 360 / 4096)
    local function rotate(a, b)
        local p = item.AxisY * a + item.AxisZ * b
        return Vector3.new(math.floor(p.X / 4096), math.floor(p.Y / 4096), math.floor(p.Z / 4096))
    end
    item:SetAxes(item.AxisX, rotate(z.Z, z.X), rotate(-z.X, z.Z))
    if not script.Bounce.Value then
        return
    end
    if count == 0 then
        count = game.Workspace.Random:Next() % 4 + 6
        velocity = -8 * (count + 1)
        height = item.Position.Y
    else
        count = count - 1
        velocity = velocity + 16
        height = height + velocity
        item.Position = Vector3.new(item.Position.X, height, item.Position.Z)
    end
end)
