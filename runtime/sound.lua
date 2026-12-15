local lookup, emit, Vector3, game = ...
local floor = math.floor
local PLAY = 0
local LOOP = 1
local UPDATE = 2
local STOP = 3
local function range(group)
    if not group then
        return 0, 23
    end
    local first = group.FirstVoice
    local last = group.LastVoice
    assert(
        group.ClassName == "SoundGroup"
            and type(first) == "number"
            and type(last) == "number"
            and first % 1 == 0
            and last % 1 == 0
            and first >= 0
            and first <= last
            and (last <= 23 or (first == 24 and last == 24)),
        "SoundGroup needs an inclusive effect range within 0..23 or channel 24 alone for music"
    )
    return first, last
end
-- MR_SOUND.C inserts each moving source at the head of the list.
-- Losing the voice at MaxRadius leaves the source in its original place.
local sources = {}
local ordered = {}
local function register(sound)
    local source = sources[sound]
    if not source then
        source = { sound = sound }
        sources[sound] = source
        ordered[#ordered + 1] = source
    end
    return source
end
local inRange = {}
local started = {}
local function silence(sound)
    inRange[sound] = nil
    if sources[sound] then
        sources[sound].voice = nil
    end
    if not started[sound] then
        return
    end
    started[sound] = nil
    emit("", 0, 0, 0, sound, STOP)
end
local function stop(sound)
    silence(sound)
    local source = sources[sound]
    if not source then
        return
    end
    sources[sound] = nil
    for i = #ordered, 1, -1 do
        if ordered[i] == source then
            table.remove(ordered, i)
            break
        end
    end
end
local function play(sound, offset, left, right, bend)
    if sound.Enabled == false or not sound.File or sound.File == "" then
        return
    end
    local pitch = (sound.Pitch or 0) + (offset or 0)
    -- A moving voice starts at its base pitch, then receives pitch bends.
    local start = bend and (sound.Pitch or 0) or pitch
    local variation = game.VoicePitch and game:VoicePitch(sound, start) - start or 0
    if sound.Looped then
        local existing = sources[sound]
        if existing and existing.voice then
            silence(sound)
        end
        register(sound).voice =
            { offset = offset or 0, variation = variation, left = left or 1, right = right or 1 }
        return
    end
    local volume = sound.Volume or 1
    started[sound] = true
    emit(
        sound.File,
        pitch + variation,
        volume * (left or 1),
        volume * (right or 1),
        sound,
        PLAY,
        0,
        range(sound.SoundGroup)
    )
end
-- MR_SOUND.C shifts before the square root for distance. Panning
-- uses the full vector transformed into listener space.
local function spatial(sound, listener, position, pitch, following)
    local d = (position or sound.Position) - listener.Position
    local radius = Vector3.lengthInt(Vector3.new(floor(d.X / 16), floor(d.Y / 16), floor(d.Z / 16)))
        * 16
    local near = math.max(0, sound.MinRadius or 0)
    local far = sound.MaxRadius
    if sound.Enabled == false or not sound.File or sound.File == "" then
        stop(sound)
        return false
    end
    local source = sound.Looped and register(sound)
    local state = source and source.voice
    if radius > far then
        if state or inRange[sound] then
            silence(sound)
        end
        return false
    end
    if following and not sound.Looped and inRange[sound] then
        return true
    end
    local angle = floor(1024 * math.max(0, radius - near) / math.max(1, far - near))
    local sine = floor(math.sin(angle * math.pi / 2048) * 4096 + 0.5)
    local steps = math.max(1, sound.VolumeSteps or 127)
    local volume = floor((4096 - sine) * steps / 128)
    local x = listener:LocalVector(Vector3.normal4096(d)).X
    local pan = math.max(0, math.min(8191, x + 4096))
    local left = floor(volume * (8191 - pan) / 262144) / steps
    local right = floor(volume * pan / 262144) / steps
    if state and sound.Looped then
        state.left = left
        state.right = right
        state.offset = pitch or 0
    else
        play(sound, pitch, left, right, following)
    end
    return true
end
local function follow(sound, listener, position, pitch)
    inRange[sound] = spatial(sound, listener, position, pitch, true) or nil
    return inRange[sound]
end
local function bend(sound, semitones)
    local state = sources[sound] and sources[sound].voice
    if state then
        state.offset = semitones
    end
end
for _, object in pairs(lookup) do
    if object.ClassName == "Sound" then
        range(object.SoundGroup)
        object.Play = play
        object.Stop = stop
        object.PlayAt = spatial
        object.Follow = follow
        object.SetPitchBend = bend
    elseif object.ClassName == "SoundGroup" then
        range(object)
    end
end
-- Synchronize sustained voices only during realtime playback. Frame stepping
-- stays silent and a volume change keeps the current playback position.
return function()
    for i = #ordered, 1, -1 do
        local sound = ordered[i].sound
        local state = ordered[i].voice
        if not sound.Parent or not sound.Looped or sound.Enabled == false or sound.File == "" then
            stop(sound)
        elseif state then
            local first, last = range(sound.SoundGroup)
            local gain = sound.Volume or 1
            local pitch = (sound.Pitch or 0) + state.offset + state.variation
            local left = gain * state.left
            local right = gain * state.right
            if first ~= state.first or last ~= state.last then
                if state.file then
                    emit("", 0, 0, 0, sound, STOP)
                end
                state.first = first
                state.last = last
                state.file = nil
            end
            if
                sound.File ~= state.file
                or left ~= state.lastLeft
                or right ~= state.lastRight
                or pitch ~= state.lastPitch
                or sound.LoopStart ~= state.start
            then
                local command = sound.File ~= state.file and LOOP or UPDATE
                state.file = sound.File
                state.start = sound.LoopStart
                state.lastLeft = left
                state.lastRight = right
                state.lastPitch = pitch
                started[sound] = true
                emit(state.file, pitch, left, right, sound, command, state.start or 0, first, last)
            end
        end
    end
end
