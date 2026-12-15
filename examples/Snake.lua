-- ent_org.c script_org_snake and ENTSTROrgUpdateLogSnake.
local snake = script.Parent
local player = game.Players.Player1
local V = Vector3.new
local floor = math.floor
local direction = 1
local z = 0
local visible = snake.Visible
snake.Reset:connect(function()
    direction = 1
    z = 0
    script.Hiss:Stop()
end)

game.Tick:connect(function()
    if not snake.Parent then
        return
    end
    local log = script.Log and script.Log.Value
    if log then
        if not log.Parent then
            snake.Visible = false
            script.Hiss:Stop()
            return
        end
        local limit =
            math.abs(floor(math.sqrt(snake.RadiusSquared)) - floor(math.sqrt(log.RadiusSquared)))
        if direction == 1 and z >= limit then
            direction = -1
        elseif direction == -1 and z <= -limit then
            direction = 1
        end
        -- WORLD_SHIFT discards the fractional byte on every update.
        z = z + direction * floor(script.Speed.Value / 256)
        -- The offset continues to advance even when the log is absent.
        snake.Visible = visible
            and log.Visible
            and (not script.UseMapGroups.Value or workspace.LiveEntities:IsLive(log))
        if snake.Visible then
            snake.Position = log.Position + log:WorldVector(V(0, log.BoundsOrigin.Y, z))
            snake:SetAxes(log.AxisX * direction, log.AxisY, log.AxisZ * direction)
        end
    else
        snake.Visible = visible
            and (not script.UseMapGroups.Value or workspace.LiveEntities:IsLive(snake))
        if not snake.Visible then
            script.Hiss:Stop()
            return
        end
    end
    script.Hiss:Follow(player.Character, snake.Position)
end)
