-- Keep Value out of the raw table so every assignment reaches __newindex.
local lookup, Vector3, signal, objects = ...
local function finite(v)
    return type(v) == "number" and math.abs(v) < math.huge
end
local valid = {
    NumberValue = finite,
    IntValue = function(v)
        return finite(v) and v == math.floor(v) and v >= -2147483648 and v <= 2147483647
    end,
    BoolValue = function(v)
        return type(v) == "boolean"
    end,
    StringValue = function(v)
        return type(v) == "string"
    end,
    Vector3Value = function(v)
        return type(v) == "table" and finite(v.X) and finite(v.Y) and finite(v.Z)
    end,
    ObjectValue = function(v)
        return v == nil or objects[v] == true
    end,
}
valid.FileNameValue = valid.StringValue
local function bind(obj, check)
    local vector = obj.ClassName == "Vector3Value"
    local changed = signal()
    local inherited = getmetatable(obj).__index
    local value
    local function assign(nextValue)
        assert(check(nextValue), obj.Name .. " expects a valid " .. obj.ClassName .. " value")
        if nextValue == value then
            return
        end
        if vector then
            if
                value
                and value.X == nextValue.X
                and value.Y == nextValue.Y
                and value.Z == nextValue.Z
            then
                return
            end
            value = Vector3.new(nextValue.X, nextValue.Y, nextValue.Z)
        else
            value = nextValue
        end
        changed:fire(nextValue)
    end
    assign(rawget(obj, "Value"))
    rawset(obj, "Value", nil)
    setmetatable(obj, {
        __index = function(self, key)
            if key == "Value" then
                if vector then
                    return Vector3.new(value.X, value.Y, value.Z)
                end
                return value
            end
            if key == "Changed" then
                return changed
            end
            return inherited(self, key)
        end,
        __newindex = function(self, key, v)
            if key == "Value" then
                assign(v)
            elseif key == "Changed" then
                error("Changed is read-only", 2)
            else
                rawset(self, key, v)
            end
        end,
    })
end
for _, obj in pairs(lookup) do
    local check = valid[obj.ClassName]
    if check then
        bind(obj, check)
    end
end
