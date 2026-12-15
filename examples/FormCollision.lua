-- COLLIDE.C CollideFrogWithEntities and ReactFrogWithForm.
local player = game.Players.Player1
local frog = player.Character
local m = player.Motion
local function flag(square, bit)
    return math.floor(square.Flags / bit) % 2 == 1
end
local colliders = game:GetColliders()
-- ReactFrogWithCollPrim uses the first primitive hit, even on models
-- with a rectangular form. Only the form callback may opt into both.
local function primitive(item, box)
    if box.Reaction == "Bounce" then
        m:launchBounce()
    elseif box.Reaction == "Deadly" then
        local death = item.DeathAnimation or "Squished"
        player:Die(death)
        if death == "Squished" and item.Flatten ~= false then
            local function flat(v)
                return Vector3.new(v.X, 0, v.Z)
            end
            frog:SetAxes(flat(frog.AxisX), flat(frog.AxisY), flat(frog.AxisZ))
        end
    end
end
local function react(item, point, box, contact, square)
    if box then
        box.Touched:fire(player, point, contact)
    end
    item.Touched:fire(player, point, box, contact, square)
    if player.State ~= "Playing" then
        return
    end
    if box and box.Reaction ~= "Inherit" then
        primitive(item, box)
        return
    end
    if item.Collision == "Hazard" then
        player:Die(item.DeathAnimation or "Squished")
    elseif item.Collision == "Platform" then
        if not square or flag(square, 2) then
            m:attach(item, point, square)
        elseif flag(square, 4096) then
            player:Die("Pop")
        elseif flag(square, 4) then
            player:Die(item.DeathAnimation or "Squished", item)
        elseif flag(square, 32) and not flag(square, 16) then
            -- ReactFrogWithForm centres the launch over the entity origin.
            local p = item.Position
            m.pos = Vector3.new(p.X * m.unit, m.pos.Y, p.Z * m.unit)
            frog.Position = m.integer(m.pos)
            m:launchBounce()
            m.forbidden = item
        end
    elseif item.Collision == "Checkpoint" then
        item.Landed:fire(player)
        game.Landed:fire(player, item)
    end
end

function m:checkForms(p)
    -- FROG_JUMP_FROM_COLLPRIM suppresses both primitive and form checks
    -- until the rebound lands, including later contacts in this pass.
    if self.jump and self.jump.fromPrimitive then
        return
    end
    -- COLLIDE.C saves the forbidden entity once. Landing can change both
    -- the current carrier and the position used for the next contact.
    local forbidden = self.forbidden
    local nearby = player.Nearby and player:Nearby(colliders, p) or colliders
    for _, item in ipairs(nearby) do
        local kind = item.Collision
        if
            item ~= self.support
            and item ~= forbidden
            and kind
            and kind ~= "None"
            and (kind ~= "Checkpoint" or not self.jump or self.jump.mode == "Land")
        then
            local point, box, contact, square = game:Contact(item, frog.Position, frog)
            if point then
                react(item, point, box, contact, square)
                if self.jump and self.jump.fromPrimitive then
                    return
                end
                if player.State ~= "Playing" then
                    return
                end
            end
        end
    end
end
