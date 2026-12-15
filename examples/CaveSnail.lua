-- Build 71's cave form 14 is static despite the PATH_INFO in CAV3.
-- UseAuthoredPath opts into the unused path data stored in the level.
local snail = script.Parent
if script.UseAuthoredPath.Value then
    snail.StaticGroup = false
    snail.Path = script.Path.Value
    snail.PathOffset = script.PathOffset.Value
    snail.Segment = script.Segment.Value
    snail.Distance = script.Distance.Value
    snail.Speed = script.Speed.Value
    snail.Backwards = script.Backwards.Value
    snail.Repeat = script.Repeat.Value
    snail.OneShot = script.OneShot.Value
    snail.AlignToPath = script.AlignToPath.Value
    snail.ProjectOnLand = script.ProjectOnLand.Value
    snail.RunnerActive = script.RunnerActive.Value
end
local function idle() end
workspace.LiveEntities:TrackMesh(script, idle, idle)
