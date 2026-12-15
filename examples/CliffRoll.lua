-- froguser.C FroguserCliffRollSetup / FroguserCliffRollMovement.
local player = game.Players.Player1
local frog = player.Character
local m = player.Motion
local V = Vector3.new
local abs = math.abs
local function downhill(normal)
    if abs(normal.X) > abs(normal.Z) then
        if abs(normal.X) > 0x100 then
            return normal.X > 0 and 1 or 3
        end
    elseif abs(normal.Z) > 0x100 then
        return normal.Z > 0 and 0 or 2
    end
end

function m:beginRoll(first)
    local dir = downhill(self.cell.Normal)
    if not dir then
        player:Die("Squished")
        return
    end
    self.dir = dir
    local p = self.integer(self.pos)
    local goal = V(self.center(p.X), 0, self.center(p.Z)) + self.step[dir]
    local stack = game:StackAt(goal.X, goal.Z) or {}
    for _, cell in ipairs(stack) do
        if cell.Flags % 2 == 1 then
            if first and cell.Flags == 1 then
                self.cell = nil
                self.roll = { fall = true }
                return
            end
            if p.Y < cell.Height then
                local n = script.RollTicks.Value
                assert(n > 0 and n == math.floor(n), "RollTicks needs a positive integer")
                local target = V(goal.X, cell.Height, goal.Z) * self.unit
                local delta = target - self.pos
                self.speed = V(self.div(delta.X, n), self.div(delta.Y, n), self.div(delta.Z, n))
                self.roll = { left = n, target = target }
                self.cell = cell
                if first then
                    player.AnimationRequested:fire("RollRepeating")
                end
                return
            end
        end
    end
    if first and #stack == 0 then
        self.cell = nil
        self.roll = { fall = true }
    else
        player:Die("Squished")
    end
end

function m:rollDownhill()
    local r = self.roll
    if r.fall then
        self.roll = nil
        self.jump = { mode = "Freefall", falling = true }
        self.speed = V(0, 0, 0)
        player.AnimationRequested:fire("Falling")
    elseif r.left == 0 then
        self.pos = r.target
        self.roll = nil
        self.y = self.cell.Height
        self.oldY = self.cell.Height
        if math.floor(self.cell.Flags / 2048) % 2 == 1 then
            self:beginRoll(false)
        else
            player:Die("Squished")
        end
    else
        self.pos = self.pos + self.speed
        r.left = r.left - 1
        frog:FaceSurface(self.step[self.dir] * 16, self.cell.Normal)
    end
end
