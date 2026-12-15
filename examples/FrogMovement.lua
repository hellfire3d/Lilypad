-- FROG.C and COLLIDE.C. Position and velocity stay in 16.16 until the
-- transform is published. Integer division in C rounds towards zero.
local player = game.Players.Player1
local frog = player.Character
local V = Vector3.new
local floor = math.floor
local unit = 65536
local step = { [0] = V(0, 0, 256), V(256, 0, 0), V(0, 0, -256), V(-256, 0, 0) }
local zero = V(0, 0, 0)
local gravity = V(0, 16 * unit, 0)
local m = {}
player.Motion = m

local function div(a, b)
    return a < 0 and math.ceil(a / b) or floor(a / b)
end
local function integer(p)
    return V(floor(p.X / unit), floor(p.Y / unit), floor(p.Z / unit))
end
local function center(x)
    return floor(x / 256) * 256 + 128
end
m.div = div
m.integer = integer
m.center = center
m.step = step
m.unit = unit
local function flag(square, bit)
    return square and floor(square.Flags / bit) % 2 == 1
end
local function quadrant(yaw)
    return floor(yaw / 90 + 0.5) % 4
end
m.flag = flag
function m:groundMatrix()
    local normal = m.cell and m.cell.Normal
    if not normal or normal.X == 0 and normal.Y == 0 and normal.Z == 0 then
        normal = V(0, -4096, 0)
    end
    frog:FaceSurface(step[m.dir] * 16, normal)
end

function m:reset(spawn, slow)
    local p = spawn.Position
    local stack = game:StackAt(p.X, p.Z)
    self.cell = stack and stack[#stack]
    if spawn.FollowGround and self.cell then
        p = self.cell.Center or V(p.X, self.cell.Height, p.Z)
    end
    self.dir = quadrant(spawn.Yaw)
    self.angle = 0
    self.support = nil
    self.forbidden = nil
    self.jump = nil
    self.stun = 0
    self.relative = nil
    self.centerTicks = 0
    self.roll = nil
    self.spring = nil
    self.targetY = 0
    self.slide = nil
    self.freeSlide = nil
    self.restY = p.Y
    self.speed = zero
    self.bounce = slow and "Bounce" or nil
    self.hasBounced = false
    self.pos = (slow and p - V(0, 400, 0) or p) * unit
    -- ResetFrog records fr_y after lifting the frog. The start bounce
    -- changes fr_pos only, so the first jump retains this camera height.
    self.y = integer(self.pos).Y
    self.oldY = self.y
    self.perfect = 0
    frog:Teleport(integer(self.pos))
    frog.Visible = true
    frog.Yaw = spawn.Yaw
    frog.Pitch = 0
    frog.Roll = 0
    self:groundMatrix()
end

-- FroguserLevelStartBounceMovement and LevelStartComeToRestMovement.
local function bounce()
    if m.bounce == "Bounce" and frog.Position.Y > m.restY then
        m.hasBounced = true
        m.speed = V(0, div(-2 * m.speed.Y, 3), 0)
        if m.speed.Y > -16 * unit then
            m.bounce = "Rest"
            m.speed = zero
            return
        end
    elseif m.bounce == "Rest" and frog.Position.Y >= m.restY then
        m.bounce = nil
        m.speed = zero
        m.pos = V(m.pos.X, m.restY * unit, m.pos.Z)
        return
    end
    m.speed = m.speed + gravity
    m.pos = m.pos + m.speed
end

-- ReactFrogWithGridFlags is shared by ground and same-platform hops.
function m:react(cell)
    if not flag(cell, 1) then
        return
    end
    if flag(cell, 2048) and self.cell then
        self:beginRoll(true)
    elseif flag(cell, 2) then
        return
    elseif flag(cell, 4) then
        player:Die("Drown", "Deadly")
        script.GroundHit:Play()
    elseif flag(cell, 4096) then
        player:Die("Pop")
        script.Pop:Play()
    elseif flag(cell, 8) then
        player:Die("Drown", "Water")
    elseif flag(cell, 16) and self.beginGridSlide then
        self:beginGridSlide(false)
    elseif flag(cell, 1024) and self.beginGridSlide then
        self:beginGridSlide(true)
    elseif flag(cell, 128) and self.beginFreeSlide and self.cell then
        self:beginFreeSlide()
    elseif flag(cell, 32) then
        self:launchBounce()
    end
end

local function land()
    m:detach()
    player.View:alignToLand()
    local cell = m.cell
    m.jump = nil
    m.forbidden = nil
    m.speed = zero
    if not flag(cell, 2) and (flag(cell, 8) or flag(cell, 4) or flag(cell, 4096)) then
        frog.Position = integer(m.pos)
        -- DONT_CENTRE_WHEN_LANDED keeps the actual impact depth.
        m.y = frog.Position.Y
        m.oldY = frog.Position.Y
        m:react(cell)
        return
    end
    local p = integer(m.pos)
    frog.Position = cell.Center or V(center(p.X), cell.Height, center(p.Z))
    m.pos = frog.Position * unit
    m.y = cell.Height
    local fall = m.y - m.oldY
    m.oldY = m.y
    m:groundMatrix()
    if player.State ~= "Playing" then
        return
    end
    if flag(cell, 2048) then
        m:react(cell)
        return
    end
    m:impact(fall, flag(cell, 256))
    if player.State == "Playing" then
        m:react(cell)
    end
    if player.State == "Playing" then
        game.Landed:fire(player, nil)
    end
end

local function integrate(localMove)
    m.speed = m.speed + gravity
    if localMove then
        m.offset = m.offset + V(m.speed.X, 0, m.speed.Z)
        local item = m.support
        local p = item.Position * unit + item:WorldVector(m.offset) * item.Scale
        m.pos = V(p.X, m.pos.Y + m.speed.Y, p.Z)
        frog:FaceSurface(item:WorldVector(step[m.dir] * 16), Vector3.normal4096(frog.AxisY * -1))
    else
        m.pos = m.pos + m.speed
        if m.jump.mode == "Land" then
            m:groundMatrix()
        elseif m.jump.mode ~= "Freefall" then
            frog:FaceSurface(step[m.dir] * 16, Vector3.normal4096(frog.AxisY * -1))
        end
    end
end

-- FrogModeMovementJumping decrements before integrating. On the final
-- tick it lands or enters freefall, with no extra gravity step on land.
local function jumping(j)
    if j.mode == "Freefall" then
        if frog.Position.Y >= m.oldY and not j.falling then
            j.falling = true
            player.AnimationRequested:fire("Falling")
        end
        integrate(false)
        return
    end
    j.left = j.left - 1
    if j.left > 0 then
        if j.left == j.reverseAt then
            m.speed = V(-m.speed.X, m.speed.Y, -m.speed.Z)
        end
        integrate(m.support and j.mode ~= "Land")
    elseif j.mode == "OnForm" then
        local fall = frog.Position.Y - m.oldY
        m.localCenter = j.goal
        m.offset = j.goal * unit
        m.centerTicks = 0
        m.jump = nil
        m.forbidden = nil
        m.speed = zero
        m:storeFacing(m.support)
        m:ride()
        local square = m.support:FormSquareAt(j.goal)
        m:impact(fall, m.support.SoftLanding or flag(square, 256))
        m.oldY = m.y
        if player.State ~= "Playing" then
            return
        end
        m:react(square)
        if player.State == "Playing" then
            game.Landed:fire(player, m.support, j.goal, square)
        end
    else
        if m.support and j.mode == "Fall" then
            integrate(true)
            m:detach()
        elseif not m.support then
            -- Jumps from a form to land enter FrogLandedOnLand directly.
            -- Only ground jumps pre-snap X/Z before the tile reaction.
            m.pos = V(j.goal.X * unit, m.pos.Y, j.goal.Z * unit)
        end
        if j.mode == "Fall" then
            -- FrogModeMovementJumping reads fr_grid_x/z and fr_lwtrans
            -- before MoveFrog publishes the integrated position.
            if not m.cell then
                local p = frog.Position
                local stack = game:StackAt(p.X, p.Z) or {}
                for i = #stack, 1, -1 do
                    local cell = stack[i]
                    if flag(cell, 1) and cell.Height >= p.Y then
                        m.cell = cell
                        break
                    end
                end
            end
            m.oldY = m.y
            j.mode = "Freefall"
            m.speed = V(0, m.speed.Y, 0)
        else
            land()
        end
    end
end

function m:move()
    self.previous = self.pos
    if self.stun > 0 then
        self.stun = self.stun - 1
        if self.stun == 0 then
            player.AnimationRequested:fire("Pant")
        end
    end
    if self.bounce then
        bounce()
    elseif self.freeSlide then
        self:advanceFreeSlide()
    elseif self.slide then
        self:advanceGridSlide()
    elseif self.spring then
        self:advanceBounce()
    elseif self.roll then
        self:rollDownhill()
    elseif self.jump then
        jumping(self.jump)
    elseif self.support then
        self:centerOnPlatform()
    end
    frog.Position = integer(self.pos)
end

-- A checkpoint or hazard can interrupt a jump before the landing
-- frame. HitCheckpoint and Dying finish a jump to land in that case.
function m:finishMove()
    if player.State == "Dying" and (player.DeathReason == "Bitten" or player.DeathReason == "Mown") then
        return
    end
    if self.jump and self.jump.scripted then
        if self.jump.mode == "Freefall" and self.cell and frog.Position.Y > self.cell.Height then
            land()
        else
            jumping(self.jump)
            frog.Position = integer(self.pos)
        end
    elseif self.jump and self.jump.mode == "Land" then
        jumping(self.jump)
        frog.Position = integer(self.pos)
    elseif self.support and not self.jump then
        m:ride()
    elseif
        player.State == "Dying"
        and player.DeathReason == "Flop"
        and (script.FlopMomentum.Value or 0) > 0
    then
        -- FrogModeMovementDying retains 14/16 of each velocity component on CAV3.
        self.pos = self.pos + self.speed
        frog.Position = integer(self.pos)
        local function drag(v)
            return floor(v * script.FlopMomentum.Value)
        end
        self.speed = V(drag(self.speed.X), drag(self.speed.Y), drag(self.speed.Z))
    elseif player.State == "Dying" and player.DeathReason == "Drown" then
        frog.Position = frog.Position + V(0, 1, 0)
    end
end

function m:collide()
    local p = frog.Position
    if player.OutsideLevel and player:OutsideLevel(p) then
        player:Die("Squished")
        return
    end
    if self.jump and self.jump.mode == "Freefall" and self.cell and p.Y > self.cell.Height then
        land()
        return
    end
    if p.Y > script.DeathHeight.Value then
        frog.Position = V(p.X, script.DeathHeight.Value, p.Z)
        player:Die("Drown", "DeepWater")
        return
    end
    if self.checkForms then
        self:checkForms(p)
    end
end
