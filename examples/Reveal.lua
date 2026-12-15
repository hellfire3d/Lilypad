-- JunFindEntity links the plinth, stone statue and gold frog by slot.
local player = game.Players.Player1
local plinth = script.Plinth.Value
local stone = script.Stone.Value
local gold = script.Gold.Value
local base = plinth.Position
local statue = stone.Position
local hidden = gold.Position
player.Restarted:connect(function()
    plinth.Position = base
    stone.Position = statue
    gold.Position = hidden
    stone.Visible = true
    gold.Visible = false
    gold.Playing = false
    gold:SetAxes(gold.BasisX, gold.BasisY, gold.BasisZ)
end)
function script:Raise(step)
    plinth.Position = plinth.Position + step
    stone.Position = stone.Position + step
    gold.Position = gold.Position + step
end
script.Reveal = game:CreateSignal()
script.Reveal:connect(function()
    local owned = player.HasGold and player:HasGold(script.Theme.Value)
    if not script.Collected.Value and not owned and game.Arrival[script.Theme.Value] ~= 1 then
        return
    end
    stone.Visible = false
    gold.Visible = true
    gold:Play(script.Action.Value)
    script.Parent.Shatter:Play()
    if stone.BurstFaces then
        stone:BurstFaces()
    end
end)
