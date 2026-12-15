-- PARTICLE.C PGIN_frog_water_bubble and FrogEffectBubbleMove.
local frog = script.Parent
local V = Vector3.new
local pool = {}
local remaining
local limit
local nextSlot
local function reset()
    for _, bubble in pairs(pool) do
        bubble.billboard:Destroy()
    end
    pool = {}
    remaining = 0
    limit = 0
    nextSlot = 1
end
reset()
game.Respawned:connect(reset)
game.Died:connect(function(player, reason, cause)
    if player.Character ~= frog or (cause ~= "Water" and cause ~= "DeepWater") then
        return
    end
    remaining = script.Duration.Value
    limit = script.Capacity.Value
end)

local function drift()
    -- rand() & 0x16 retains bits 1, 2 and 4.
    local n = workspace.Random:Next()
    return math.floor(n / 2) % 4 * 2 + math.floor(n / 16) % 2 * 16 - 8
end
local function emit()
    if pool[nextSlot] then
        pool[nextSlot].billboard:Destroy()
    end
    local billboard = Instance.new("SpriteBillboard")
    billboard.Position = frog.Position
    billboard.BlendMode = "Add"
    billboard.Parent = script
    pool[nextSlot] = {
        billboard = billboard,
        velocity = frog:WorldVector(V(drift(), -6, drift())),
        life = script.Lifetime.Value,
    }
    nextSlot = nextSlot + 1
    if nextSlot > limit then
        nextSlot = 1
    end
end

game.Tick:connect(function()
    local count = limit
    if remaining > 0 then
        if remaining % 10 == 0 then
            limit = math.max(0, limit - 1)
        end
        if limit > 0 then
            emit()
        end
        remaining = remaining - 1
    end
    for i = 1, count do
        local bubble = pool[i]
        if bubble then
            local billboard = bubble.billboard
            bubble.life = bubble.life - 1
            if i > limit or bubble.life <= 0 then
                billboard:Destroy()
                pool[i] = nil
            else
                local tint = math.min(255, bubble.life * 4)
                billboard.Position = billboard.Position + bubble.velocity
                billboard.Image = script.Image.Value
                billboard.Scale = script.Scale.Value
                billboard.ImageTint = V(tint, tint, tint)
                billboard.DepthOffset = script.DepthOffset.Value
            end
        end
    end
end)
