-- Balatro's second screen on a phone, through launchme. Copyright (C) 2026 uxandai, GPL-3.0-or-later.
--
-- Stands in on Windows, Linux and macOS for the native Android module "dsbridge" of balatro-dualscreen-thor
-- (https://github.com/rosbean/balatro-dualscreen, GPL-3.0). The overlay in dualscreen/ is that project's own and is not
-- changed: it asks this file whether a second screen is there, hands it the pictures and takes the touches from it. How a
-- touch becomes a tap, a hold or a drag follows its CompanionProbeView.java.
--
-- The other end is launchme on this computer (docs/SECOND_SCREEN.md in its repository). Without it, or with no phone
-- looking, available() is false and the game is the ordinary one.
local WIDTH, HEIGHT = 1240, 1080 -- The panel the overlay was made for; the phone fits it in whole.
local PORT = 47613
local FRAME = 1 / 30
local SLOP = 24                  -- A finger that moved less is still a tap.

local ds = {}
local frames = love.thread.getChannel("launchme_second_screen_frames")
local touches = love.thread.getChannel("launchme_second_screen_touches")
local state = love.thread.getChannel("launchme_second_screen_state")

-- Everything about the connection is on a thread: a slow one must not hold the game.
local worker = love.thread.newThread([[
local port, width, height = ...
require "love.timer"
local socket = require "socket"
local frames = love.thread.getChannel("launchme_second_screen_frames")
local touches = love.thread.getChannel("launchme_second_screen_touches")
local state = love.thread.getChannel("launchme_second_screen_state")

local function bytes(value, count)
    local out = {}
    for i = count, 1, -1 do out[i] = string.char(value % 256); value = math.floor(value / 256) end
    return table.concat(out)
end
local function number(text, at, count)
    local out = 0
    for i = at, at + count - 1 do out = out * 256 + text:byte(i) end
    return out
end
local function message(kind, content) return kind .. bytes(#content, 4) .. content end

local function session()
    local link = socket.tcp()
    link:settimeout(2)
    if not link:connect("127.0.0.1", port) then link:close(); return end
    link:setoption("tcp-nodelay", true)
    link:settimeout(5)
    link:send("GET /second-screen HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: Upgrade\r\nUpgrade: launchme-second-screen\r\n\r\n")
    local first = link:receive("*l")
    if not first or not first:find(" 101 ", 1, true) then link:close(); return end
    repeat local line = link:receive("*l") until not line or line == ""
    local function send(data)
        local at = 1
        while at <= #data do
            local last, _, part = link:send(data, at)
            if last then return true end
            if not part or part < at then return false end -- Nothing went out within the time: launchme is gone.
            at = part + 1
        end
        return true
    end
    if not send(message("H", ('{"name":"Balatro","app":"2379780","width":%d,"height":%d}'):format(width, height))) then link:close(); return end
    local data, count, good, last_send = "", 0, true, love.timer.getTime()
    while good do
        local frame = frames:demand(0.004)
        while frames:getCount() > 0 do frame = frames:pop() or frame end -- Only the newest.
        if frame then
            count = (count + 1) % 4294967296
            local pixels = type(frame) == "string" and frame or frame:getString()
            if type(frame) ~= "string" then frame:release() end
            link:settimeout(5)
            good = send("R" .. bytes(#pixels + 8, 4) .. bytes(count, 4) .. bytes(width, 2) .. bytes(height, 2)) and send(pixels)
            last_send = love.timer.getTime()
        elseif love.timer.getTime() - last_send >= 2 then
            -- A reset on Windows can leave nonblocking receives timing out forever.
            -- Probe an idle connection with an empty extension message (no picture).
            link:settimeout(2)
            good = send(message("P", ""))
            last_send = love.timer.getTime()
        end
        link:settimeout(0)
        local whole, problem, part = link:receive(4096)
        data = data .. (whole or part or "")
        -- Nonblocking reads normally time out. A Windows connection reset can
        -- report a different error than "closed" and must also end the session.
        if problem and problem ~= "timeout" then good = false end
        while #data >= 5 do
            local length = number(data, 2, 4)
            if #data < 5 + length then break end
            local kind, content = data:sub(1, 1), data:sub(6, 5 + length)
            data = data:sub(6 + length)
            if kind == "V" and length >= 1 then state:clear(); state:push(content:byte(1)) end
            if kind == "T" and length >= 6 then touches:push({ content:byte(1), content:byte(2), number(content, 3, 2), number(content, 5, 2) }) end
        end
    end
    link:close()
end

while true do
    pcall(session)
    state:clear(); state:push(0)
    love.timer.sleep(3) -- launchme may start later.
end
]])
worker:start(PORT, WIDTH, HEIGHT)

local viewers = 0
function ds.available()
    local told = state:pop()
    if told then viewers = told end
    return viewers > 0
end
function ds.panel_size() return WIDTH .. "x" .. HEIGHT end

-- Pictures -----------------------------------------------------------------------------------------------------------
local ok_ffi, ffi = pcall(require, "ffi")
local sent_at = 0
local function due() -- Thirty a second are enough for cards, and half the work of sixty.
    local now = love.timer.getTime()
    if now - sent_at < FRAME * 0.9 or frames:getCount() > 0 then return false end
    sent_at = now
    return true
end
if ok_ffi and love.data and love.data.newByteData then
    function ds.push_pixels2(pointer, size, w, h) -- The game's memory is good only during this call.
        if w ~= WIDTH or h ~= HEIGHT or size ~= w * h * 4 then return false end
        if viewers == 0 or not due() then return true end
        local copy = love.data.newByteData(size)
        ffi.copy(copy.getFFIPointer and copy:getFFIPointer() or copy:getPointer(), pointer, size)
        frames:push(copy)
        return true
    end
end
function ds.push_pixels(data, w, h)
    if w ~= WIDTH or h ~= HEIGHT or #data ~= w * h * 4 then return false end
    if viewers > 0 and due() then frames:push(data) end
    return true
end

-- Touches ------------------------------------------------------------------------------------------------------------
-- The overlay's snapshot says which generation of the hand the player sees and where its cards are.
local generation, cards = 0, {}
function ds.push(snapshot)
    generation = tonumber(snapshot:match(";gen=(%d+)")) or generation
    cards = {}
    for card in (snapshot:match(";cards=([^;]*)") or ""):gmatch("[^|]+") do
        local x, y, w, h = card:match("(-?%d+),(-?%d+),(-?%d+),(-?%d+)$")
        cards[#cards + 1] = { x = tonumber(x) or 0, y = tonumber(y) or 0, w = tonumber(w) or 0, h = tonumber(h) or 0 }
    end
    return true
end
local function card_at(x, y) -- A later card lies over an earlier one; counted from 0, as the overlay does.
    for i = #cards, 1, -1 do
        local c = cards[i]
        if c.w > 0 and c.h > 0 and x >= c.x and x < c.x + c.w and y >= c.y and y < c.y + c.h then return i - 1 end
    end
    return -1
end

local queue = {}
local function emit(name, argument) queue[#queue + 1] = name .. ":" .. (argument or "") .. ":" .. generation end
local finger, down_x, down_y, card, dragging = nil, 0, 0, -1, false
local function touched(phase, which, x, y)
    if phase == 0 then
        if finger then return end -- One finger plays.
        finger, down_x, down_y, dragging, card = which, x, y, false, card_at(x, y)
        emit("HOVER_AT", x .. "|" .. y)
        return
    end
    if which ~= finger then return end
    if phase == 1 then
        if card < 0 or (not dragging and (x - down_x) ^ 2 + (y - down_y) ^ 2 < SLOP ^ 2) then return end
        dragging = true
        emit("DRAG_CARD", card .. "|" .. x .. "|" .. y)
        return
    end
    if dragging then emit("DRAG_END") end
    emit("HOVER_END")
    if phase == 2 and not dragging then emit("CLICK", x .. "|" .. y) end -- A cancelled touch does nothing.
    finger, dragging, card = nil, false, -1
end
function ds.poll()
    if #queue == 0 then
        local move
        while touches:getCount() > 0 do
            local touch = touches:pop()
            if touch[1] == 1 then move = touch -- Only the last of several moves.
            else
                if move then touched(unpack(move)); move = nil end
                touched(unpack(touch))
            end
        end
        if move then touched(unpack(move)) end
    end
    return table.remove(queue, 1)
end

-- The overlay asks for its picture where the Android build keeps it; here it lies in the mod's own folder, which is in the
-- game's save folder.
local new_image = love.graphics and love.graphics.newImage
if new_image then
    love.graphics.newImage = function(what, ...)
        if type(what) == "string" and what:find("^dualscreen/") and not love.filesystem.getInfo(what) then
            for _, folder in ipairs(love.filesystem.getDirectoryItems("Mods")) do
                local file = "Mods/" .. folder .. "/" .. what
                if love.filesystem.getInfo(file) then return new_image(file, ...) end
            end
        end
        return new_image(what, ...)
    end
end

return ds
