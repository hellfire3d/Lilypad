-- SCRIPT_CB_SWP_OIL_DRUM, PALLET and RACCOON consume the previous hit.
script.Parent.Landed:connect(function()
    wait(1)
    script.Impact:Play()
    if script.Splash then
        script.Splash:Play()
    end
end)
