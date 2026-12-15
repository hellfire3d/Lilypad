-- ENTSTRSwpCreateRat and ENTSTRSwpUpdateRat use 4 fractional bits.
local rat = script.Parent
local floor = math.floor
local V = Vector3.new
local phase
local time
local duration
local velocity
local position
local function reset()
    phase = "Start"
    position = script.Start.Value * 16
    rat:Teleport(script.Start.Value)
end
reset()
rat.Reset:connect(reset)
local function travel(name, from, to, speed)
    local d = to - from
    local div = game.Players.Player1.Motion.div
    duration = floor(Vector3.lengthInt(d) / speed)
    velocity = V(div(d.X * 16, duration), div(d.Y * 16, duration), div(d.Z * 16, duration))
    time = 0
    phase = name
    rat:Play(name == "Run" and "Action0" or "Action1", true)
end
game.Tick:connect(function()
    if phase == "Start" then
        travel("Jump", script.Start.Value, script.RunStart.Value, 30)
    elseif phase == "Land" then
        rat:Play("Action2", false)
        phase = "Roll"
        time = 0
    elseif phase == "Roll" then
        time = time + 1
        if time == 24 then
            travel("Run", script.RunStart.Value, script.RunEnd.Value, floor(script.Speed.Value / 30))
        end
    elseif phase == "Restart" then
        reset()
    else
        position = position + velocity
        local lift = 0
        if phase ~= "Run" then
            local angle = time * floor(2048 / duration)
            local sine = floor(4096 * math.sin(angle * math.pi / 2048) + 0.5)
            lift = floor(sine * 250 / 4096)
        end
        rat.Position = V(floor(position.X / 16), floor(position.Y / 16) - lift, floor(position.Z / 16))
        time = time + 1
        if time == duration then
            if phase == "Run" then
                travel("Dive", script.RunEnd.Value, script.Finish.Value, 30)
            elseif phase == "Jump" then
                phase = "Land"
            else
                phase = "Restart"
            end
        end
    end
end)
