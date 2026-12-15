-- script_log_splash receives the preceding collision's hit flag.
workspace.LiveEntities:TrackMesh(script)
script.Parent.Landed:connect(function()
    wait(1)
    script.Splash:Play()
end)
