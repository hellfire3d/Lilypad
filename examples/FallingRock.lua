-- ENTSTRDesUpdateFallingRock. Project each target once, then integrate in 16.16.
local rock = script.Parent
local origin = rock.Position
local model = rock.Model
local V = Vector3.new
local gravity = 0x2d800
local targets = {}
local timers = {}
for i = 1, script.Bounces.Value do
    local p = script["Target" .. i].Value
    local height = game:HeightAt(p) or p.Y
    targets[i] = V(p.X, height - (i == 1 and 128 or 0), p.Z) * 65536
    timers[i] = script["Ticks" .. i].Value
end
local position
local velocity
local delay
local index
local left
local function reset()
    rock.Model = model
    rock.Animation = ""
    rock.AnimationTick = 0
    rock.Playing = false
    rock:Teleport(origin)
    position = origin * 65536
    index = 0
    delay = script.DelayTicks.Value + 1
end
reset()
rock.Reset:connect(reset)
local function launch(i)
    local div = game.Players.Player1.Motion.div
    index = i
    left = timers[i]
    local d = targets[i] - position
    velocity = V(div(d.X, left), div(d.Y, left) - gravity * math.floor(left / 2), div(d.Z, left))
end
game.Tick:connect(function()
    if index == 0 then
        if delay == 0 then
            launch(1)
        else
            delay = delay - 1
        end
    elseif index > #targets then
        if not rock.Playing then
            reset()
            delay = 0
        end
    else
        velocity = velocity + V(0, gravity, 0)
        position = position + velocity
        local integer = game.Players.Player1.Motion.integer
        rock.Position = integer(position) - V(0, 128, 0)
        local z = Vector3.normal4096(integer(velocity))
        local x = Vector3.normal4096(V(z.Z, 0, -z.X))
        rock:SetAxes(x, Vector3.cross4096(z, x), z)
        if left > 0 then
            left = left - 1
        elseif index < #targets then
            position = V(targets[index].X, position.Y, targets[index].Z)
            launch(index + 1)
        else
            index = index + 1
            rock.Model = script.Impact.Value
            rock:Play("Action0", false)
        end
    end
end)
