-- ENTITY.C EntityLinkToMapGroup, COLLIDE.C and FrogGetNearestTongueTarget.
-- The original lists prepend moving objects after linking the static forms.
local player = game.Players.Player1
local floor = math.floor
local min = math.min
local max = math.max
local function div(n, d)
    if n < 0 then
        return -floor(-n / d)
    end
    return floor(n / d)
end

function player:Nearby(items, origin)
    local base = script.Origin.Value
    local w = script.Columns.Value
    local h = script.Rows.Value
    local dx = script.Width.Value
    local dz = script.Depth.Value
    assert(
        w >= 1 and h >= 1 and w == floor(w) and h == floor(h) and dx > 0 and dz > 0,
        "Invalid map group dimensions"
    )
    local x = div(origin.X - base.X, dx)
    local z = div(origin.Z - base.Z, dz)
    local lists = {}
    for i = 1, #items do
        local item = items[i]
        if item.Parent and item.Visible then
            local p = item.Path and item.PathPosition or item.Position
            local a = min(w - 1, max(0, div(p.X - base.X, dx))) - x
            local b = min(h - 1, max(0, div(p.Z - base.Z, dz))) - z
            if a >= -1 and a <= 1 and b >= -1 and b <= 1 then
                local slot = 2 * ((b + 1) * 3 + a + 1) + (item.StaticGroup and 2 or 1)
                local list = lists[slot]
                if not list then
                    list = {}
                    lists[slot] = list
                end
                list[#list + 1] = item
            end
        end
    end
    local result = {}
    for i = 1, 18 do
        local list = lists[i]
        if list then
            for j = #list, 1, -1 do
                result[#result + 1] = list[j]
            end
        end
    end
    return result
end
