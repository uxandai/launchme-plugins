function love.conf(t) -- No window: the bridge is tried without the game and without anything on the screen.
    t.identity = "launchme-second-screen-test"
    t.modules.window, t.modules.graphics, t.modules.audio, t.modules.joystick = false, false, false, false
end
