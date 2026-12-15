-- ent_gen.c ENTSTRGenUpdateCheckPoint. The entity update reads the
-- preceding cel before the animation environment advances.
local goal = script.Parent
local player = game.Players.Player1
local mode = "Waiting"
goal.Echo = game:CreateSignal()
goal.Echo:connect(function()
    mode = "ReplyPending"
    script.Reply:PlayAt(player.Character, goal.Position)
end)
goal:Play(script.IdleAction.Value)
goal.Reset:connect(function()
    mode = "Waiting"
    if goal.Visible then
        goal:Play(script.IdleAction.Value)
    end
end)

game.Tick:connect(function()
    if not goal.Visible then
        return
    end
    local count = goal:GetAnimationLength()
    local cel = (goal.AnimationTick - 1) % count
    if mode == "Waiting" then
        if cel ~= 0 or script.JumpChance.Value <= 0 then
            return
        end
        local p = player.Character.Position - goal.Position
        if
            p.X * p.X + p.Y * p.Y + p.Z * p.Z < script.JumpRange.Value ^ 2
            and workspace.Random:OneIn(script.JumpChance.Value)
        then
            goal:Play(script.JumpAction.Value)
            mode = "Jump"
        end
    elseif mode == "ReplyPending" then
        if cel == 0 then
            goal:Play(script.ReplyAction.Value)
            mode = "Reply"
        end
    elseif cel == count - 1 then
        goal:Play(script.IdleAction.Value)
        mode = "Waiting"
    end
end)
