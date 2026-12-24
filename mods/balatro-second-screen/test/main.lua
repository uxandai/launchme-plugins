-- The bridge without Balatro: `love test <folder of the mod> <seconds>`, with launchme (or its second_screen_tests --serve)
-- on this computer and its page open. Draws a hand of cards by itself and prints what the touches became.
local folder, seconds = arg[2], tonumber(arg[3] or "8")
local function load_as(name, file)
    package.preload[name] = function() return assert(loadfile(folder .. "/" .. file))() end
end
load_as("dsbridge", "dsbridge.lua"); load_as("dualscreen.bridge", "dualscreen/bridge.lua")
local bridge = require "dualscreen.bridge"
assert(bridge.native_available, "the overlay does not see the bridge")
local w, h = bridge.panel_size()
assert(w == 1240 and h == 1080)
bridge.push({ mode = "RUN", cards = { { rank = "A", suit = "S", x = 200, y = 600, w = 240, h = 320 }, { rank = "K", suit = "H", x = 420, y = 600, w = 240, h = 320 } } })
local start, shown, pushed, image = love.timer.getTime(), false, 0, love.image.newImageData(w, h)
function love.update()
    local now = love.timer.getTime() - start
    if now > seconds then print("pushed " .. pushed); love.event.quit() return end
    local up = bridge.companion_showing()
    if up ~= shown then shown = up; print("second screen: " .. tostring(up)) end
    for _, event in ipairs(bridge.poll_events()) do print(event.name .. " " .. event.arg) end
    if up then
        local ffi = require "ffi"
        local pixels = ffi.cast("uint32_t*", image:getFFIPointer())
        ffi.fill(pixels, w * h * 4, 40)
        for c = 0, 1 do for y = 600, 919 do for x = 200 + c * 220, 439 + c * 220 do pixels[y * w + x] = c == 0 and 0xFFE8E8E8 or 0xFF3040D0 end end end
        for y = 60, 119 do for x = 0, 59 do pixels[y * w + (math.floor(now * 200) % (w - 60)) + x] = 0xFF20D0FF end end
        for i = 0, w * h - 1 do pixels[i] = bit.bor(pixels[i], 0xFF000000) end
        if bridge.push_pixels_data(image, w, h) then pushed = pushed + 1 end
    end
    love.timer.sleep(1 / 60)
end
