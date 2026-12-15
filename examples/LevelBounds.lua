-- COLLIDE.C and ENTITY.C use the same pair of map markers.
local player = game.Players.Player1
local function outside(p)
    local a = script.TopLeft.Value
    local b = script.BottomRight.Value
    return math.max(0, a.X - p.X, p.X - b.X) + math.max(0, b.Z - p.Z, p.Z - a.Z)
end
function player:OutsideLevel(p)
    return outside(p) > 0
end

local items = {}
for _, item in ipairs(script.Entities.Value:GetDescendants()) do
    if item.ClassName == "MeshEntity" then
        items[#items + 1] = item
    end
end
local faded = {}
game.Tick:connect(function()
    for _, item in ipairs(items) do
        if item.Parent then
            local distance = outside(item.Position)
            if distance > 0 then
                faded[item] = faded[item] or item.Tint
                local c = math.max(0, 128 - math.floor(distance / 2 ^ script.FadeShift.Value))
                item.Tint = Vector3.new(c, c, c)
            elseif faded[item] then
                if not item.OverrideAmbient then
                    item.Tint = faded[item]
                end
                faded[item] = nil
            end
        end
    end
end)
