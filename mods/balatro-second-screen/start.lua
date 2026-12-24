require "dualscreen.init"
do -- The overlay limits the frame rate all the time, for a handheld's battery. On a computer only while the phone is looking.
    local update, own = love.update, nil
    function love.update(...)
        if G and G.FPS_CAP ~= 60 and G.FPS_CAP ~= 120 then own = G.FPS_CAP end
        update(...)
        if G and not DS.companion_present then G.FPS_CAP = own end
    end
end
