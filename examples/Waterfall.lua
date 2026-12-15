-- ent_gen.c GenBlockWaterFallCollPrimCallback and FROG.C FROG_FALL.
script.Parent.Touched:connect(function(player, point, box)
    local m = player.Motion
    if not box or box.Reaction ~= "Form" or not m.support or player.State ~= "Playing" then
        return
    end
    m:detach()
    m.speed = Vector3.new(0, 0, 0)
    m.jump = { mode = "Freefall", falling = true }
    m.cell = nil
    m.forbidden = nil
    m.slide = nil
    m.freeSlide = nil
    player.AnimationRequested:fire(script.FallAction.Value)
end)
