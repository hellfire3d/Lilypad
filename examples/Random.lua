-- SYSTEM.H keeps libc rand (BIOS A0/2F). One stream spans level transfers.
local session = game.Session
function script:Seed(value)
    assert(
        value == math.floor(value) and value >= 0 and value < 4294967296,
        "Expected a 32-bit unsigned seed"
    )
    session.RandomState = value
end

if not session.RandomState or not script.ContinueStream.Value then
    script:Seed(script.InitialSeed.Value)
end

function script:Next()
    local state = session.RandomState
    -- Split 0x41c64e6d to keep every product exact in Lua 5.1 doubles.
    -- The high word times the high word drops out modulo 2^32.
    state = (state * 0x4e6d + (state % 65536) * 0x41c60000 + 12345) % 4294967296
    session.RandomState = state
    return math.floor(state / 65536) % 32768
end

-- Original chance checks compare the remainder with 1. Allow level
-- authors to force or disable an event with denominators 1 and 0.
function script:OneIn(n)
    return n == 1 or (n > 1 and self:Next() % n == 1)
end

-- MR_SOUND.C MRSNDPlaySound masks a single draw when the voice starts.
-- The imported value 60 gives a mask of 59, not a uniform interval.
function game:VoicePitch(sound, pitch)
    local mod = sound.PitchMod or 0
    if pitch ~= 0 or mod == 0 then
        return pitch
    end
    assert(mod > 0 and mod <= 65535 and mod % 1 == 0, "Invalid PitchMod")
    local mask = mod - 1
    local value = script:Next()
    local bit = 1
    local fine = 0
    while bit <= mask do
        if math.floor(mask / bit) % 2 == 1 and math.floor(value / bit) % 2 == 1 then
            fine = fine + bit
        end
        bit = bit * 2
    end
    return fine / 128 - math.floor(mod / 256)
end
