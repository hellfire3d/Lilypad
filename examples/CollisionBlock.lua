-- GenBlockCollPrimCallback in ent_gen.c.
script.Parent.Touched:connect(function(player, point, box)
    if box and box.Reaction == "Form" and player.State == "Playing" and player.Motion.jump then
        player:Die("Squished")
    end
end)
