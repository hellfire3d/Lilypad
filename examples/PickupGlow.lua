-- PARTICLE.C Pickup_move and Pickup_disp. The generator starts at phase
-- zero, steps by 0x100 per tick and uses a 16.16 scale for the glow quad.
local pickup = script.Parent
local base = pickup.GlowScale
local phase = 0
game.Tick:connect(function()
    if not pickup.Parent or not pickup.Visible then
        phase = 0
        pickup.GlowScale = base
        return
    end
    phase = (phase + 256) % 4096
    local sine = math.floor(math.sin(phase * math.pi / 2048) * 4096 + 0.5)
    pickup.GlowScale = base * (14336 + sine) / 14336
end)
