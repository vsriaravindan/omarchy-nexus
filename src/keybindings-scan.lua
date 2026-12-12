-- Nexus keybinding introspection.
-- Loads Hyprland's Lua config with a capture stub for hl.bind/hl.unbind.
-- Prints one JSON object per effective binding.

local modifiers = { SHIFT = 1, CTRL = 4, CONTROL = 4, ALT = 8, SUPER = 64, META = 64 }

local function split_keys(keys)
    local modmask, key = 0, ""
    for part in tostring(keys or ""):gmatch("[^+]+") do
        local value = part:gsub("^%s+", ""):gsub("%s+$", "")
        local modifier = modifiers[string.upper(value)]
        if modifier then
            modmask = modmask + modifier
        else
            key = value
        end
    end
    return modmask, key
end

local function json_escape(value)
    local text = tostring(value or "")
    text = text:gsub("\\", "\\\\"):gsub('"', '\\"'):gsub("\n", "\\n"):gsub("\r", "\\r"):gsub("\t", "\\t")
    text = text:gsub("[%z\1-\31]", function(character)
        return string.format("\\u%04x", string.byte(character))
    end)
    return text
end

local function json_string(value)
    return '"' .. json_escape(value) .. '"'
end

local function literal(value, seen)
    local kind = type(value)
    if kind == "string" then
        return string.format("%q", value)
    elseif kind == "number" or kind == "boolean" then
        return tostring(value)
    elseif kind == "table" then
        seen = seen or {}
        if seen[value] then
            return "nil"
        end
        seen[value] = true
        local parts, keys, length = {}, {}, #value
        for index = 1, length do
            parts[#parts + 1] = literal(value[index], seen)
        end
        for key in pairs(value) do
            if not (type(key) == "number" and key >= 1 and key <= length and math.floor(key) == key) then
                keys[#keys + 1] = key
            end
        end
        table.sort(keys, function(left, right)
            return tostring(left) < tostring(right)
        end)
        for _, key in ipairs(keys) do
            local prefix = type(key) == "string" and key:match("^[%a_][%w_]*$") and key or ("[" .. literal(key, seen) .. "]")
            parts[#parts + 1] = prefix .. " = " .. literal(value[key], seen)
        end
        seen[value] = nil
        return "{ " .. table.concat(parts, ", ") .. " }"
    end
    return "nil"
end

local function dsp_proxy(path)
    return setmetatable({}, {
        __index = function(_, key)
            return dsp_proxy(path .. "." .. tostring(key))
        end,
        __call = function(_, ...)
            local arguments, parts, advanced = { ... }, {}, false
            for index = 1, select("#", ...) do
                if type(arguments[index]) == "function" then
                    advanced = true
                end
                parts[index] = literal(arguments[index], {})
            end
            local expression = path .. "(" .. table.concat(parts, ", ") .. ")"
            if path == "hl.dsp.exec_cmd" and type(arguments[1]) == "string" and not advanced then
                return { __kind = "exec", arg = arguments[1], expr = expression }
            elseif advanced then
                return { __kind = "", expr = expression }
            end
            return { __kind = "lua", expr = expression }
        end
    })
end

local records = {}

local function add_bind(keys, dispatcher, options)
    if type(keys) ~= "string" then
        return
    end
    options = options or {}
    local description = options.description or ""
    local modmask, key = split_keys(keys)
    local kind, action = "", ""

    if type(dispatcher) == "table" then
        if dispatcher.__kind == "exec" then
            kind, action = "exec", dispatcher.arg or ""
        elseif dispatcher.__kind == "lua" then
            kind, action = "lua", dispatcher.expr or ""
        end
    elseif type(dispatcher) == "string" then
        kind, action = "exec", dispatcher
    elseif type(dispatcher) == "function" then
        local o = _G.o
        if o and o.bind_commands and o.bind_commands[dispatcher] then
            kind, action = "exec", o.bind_commands[dispatcher]
        elseif o and o.bind_expressions and o.bind_expressions[dispatcher] then
            kind, action = "lua", o.bind_expressions[dispatcher]
        end
    end

    local known = {
        description = true, locked = true, repeating = true, mouse = true,
        release = true, transparent = true, ignore_mods = true,
        non_consuming = true, long_press = true, click = true, drag = true
    }
    local advanced = kind == ""
    for option in pairs(options) do
        if not known[option] then
            advanced = true
        end
    end

    records[#records + 1] = {
        modmask = modmask,
        key = key,
        keys = keys,
        description = description,
        kind = kind,
        action = action,
        locked = options.locked == true,
        repeating = options.repeating == true,
        mouse = options.mouse == true,
        release = options.release == true,
        transparent = options.transparent == true,
        ignore_mods = options.ignore_mods == true,
        non_consuming = options.non_consuming == true,
        advanced = advanced
    }
end

local function remove_bind(keys)
    if type(keys) ~= "string" then
        return
    end
    local modmask, key = split_keys(keys)
    for index = #records, 1, -1 do
        local record = records[index]
        if record.modmask == modmask and string.upper(record.key) == string.upper(key) then
            table.remove(records, index)
        end
    end
end

local noop
noop = setmetatable({}, {
    __index = function(_, key)
        if type(key) == "number" and key ~= 1 and key ~= 0 then
            return nil
        end
        return noop
    end,
    __call = function()
        return noop
    end,
    __len = function()
        return 0
    end,
    __lt = function()
        return false
    end,
    __le = function()
        return false
    end,
    __unm = function()
        return 0
    end,
    __add = function()
        return 0
    end,
    __sub = function()
        return 0
    end,
    __mul = function()
        return 0
    end,
    __div = function()
        return 0
    end,
    __mod = function()
        return 0
    end,
    __idiv = function()
        return 0
    end,
    __pow = function()
        return 0
    end,
    __concat = function(left, right)
        if rawequal(left, noop) then
            return tostring(right)
        end
        return tostring(left)
    end,
    __tostring = function()
        return ""
    end
})

local raw_ipairs = ipairs
local raw_pairs = pairs
function ipairs(list)
    if rawequal(list, noop) then
        return function() end, list, 0
    end
    return raw_ipairs(list)
end
function pairs(list)
    if rawequal(list, noop) then
        return function() end, list, nil
    end
    return raw_pairs(list)
end

hl = setmetatable({
    dsp = dsp_proxy("hl.dsp"),
    bind = add_bind,
    unbind = remove_bind,
    get_config = function()
        return nil
    end
}, {
    __index = function()
        return noop
    end
})

local config = (os.getenv("HOME") or "") .. "/.config/hypr/hyprland.lua"
local file = io.open(config, "r")
if not file then
    io.stderr:write("nexus-scan: cannot read " .. config .. "\n")
    os.exit(2)
end
file:close()

debug.sethook(function()
    error("instruction limit exceeded")
end, "", 50000000)
local ok, err = pcall(dofile, config)
debug.sethook()
if not ok then
    io.stderr:write("nexus-scan: " .. tostring(err) .. "\n")
end

local count = 0
for _, record in ipairs(records) do
    if record.description ~= "" then
        count = count + 1
        io.write(string.format(
            '{"modmask":%d,"keys":%s,"key":%s,"description":%s,"kind":%s,"action":%s,"locked":%s,"repeating":%s,"mouse":%s,"release":%s,"transparent":%s,"ignore_mods":%s,"non_consuming":%s,"advanced":%s}\n',
            record.modmask, json_string(record.keys), json_string(record.key),
            json_string(record.description), json_string(record.kind), json_string(record.action),
            tostring(record.locked), tostring(record.repeating), tostring(record.mouse),
            tostring(record.release), tostring(record.transparent), tostring(record.ignore_mods),
            tostring(record.non_consuming), tostring(record.advanced)
        ))
    end
end

if count == 0 then
    io.stderr:write("nexus-scan: no bindings captured\n")
    os.exit(1)
end
