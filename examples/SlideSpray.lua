-- PARTICLE.C FrogEffectSlippingAdd, Move and Disp.
local player = game.Players.Player1
local frog = player.Character
local m = player.Motion
local V = Vector3.new
local pool = {}
local index = 1
local function clear()
    for _, particle in pairs(pool) do
        particle.billboard:Destroy()
    end
    pool = {}
    index = 1
end
game.Respawned:connect(clear)
game.Died:connect(clear)

local function emit()
    local v =
        frog:WorldVector(V(workspace.Random:Next() % 8 - 4, -15, -(workspace.Random:Next() % 8) - 4))
    -- rand() & 0x4f keeps bit 6 and the low four bits.
    local n = workspace.Random:Next()
    local offset = frog:WorldVector(V(n % 16 + math.floor(n / 64) % 2 * 64 - 40, 31, 0))
    if pool[index] then
        pool[index].billboard:Destroy()
    end
    local billboard = Instance.new("SpriteBillboard")
    billboard.Position = frog.Position + offset
    billboard.BlendMode = "Add"
    billboard.Parent = script
    pool[index] = { billboard = billboard, speed = v, life = script.Lifetime.Value }
    index = index % script.Capacity.Value + 1
end

game.PostSimulation:connect(function()
    if player.State ~= "Playing" or not (m.freeSlide or m.slide and m.slide.spray) then
        if index ~= 1 or next(pool) ~= nil then
            clear()
        end
        return
    end
    local v = m.speed
    if
        script.Capacity.Value > 0
        and workspace.Random:Next() % 2 == 1
        and (v.X ~= 0 or v.Y ~= 0 or v.Z ~= 0)
    then
        emit()
    end
    for i, particle in pairs(pool) do
        local billboard = particle.billboard
        particle.life = particle.life - 1
        if particle.life <= 0 then
            billboard:Destroy()
            pool[i] = nil
        else
            billboard.Position = billboard.Position + particle.speed
            particle.speed = particle.speed + V(0, script.Gravity.Value, 0)
            local c = math.min(255, particle.life * 4)
            billboard.Image = script.Image.Value
            billboard.Scale = script.Scale.Value
            billboard.ImageTint = V(c, c, c)
            billboard.DepthOffset = script.DepthOffset.Value
        end
    end
end)
