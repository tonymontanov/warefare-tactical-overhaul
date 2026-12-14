-- Temporary basis/userexec.lua. Only the dedicated command line arms it.
if not string.find(" " .. console.getCommandLine() .. " ", "%s%-%-wtobench%s") then return end
if not wto or not wto.status() then return end

local logo = game.enterLogoVideo
local function log(text)
    wto.log("bench: " .. text)
end

game.enterLogoVideo = function()
    game.enterLogoVideo = logo
    log("menu")
    game.enterMainMenu()
    console.waitFrames(40)
    if wto.airClock() ~= nil then return end
    -- Skip the post-load input prompt only in this benchmark process.
    if not wto.benchmarkLoad or not wto.benchmarkLoad() then
        log("cancelled: prompt unavailable")
        game.exit()
        return
    end
    log("load 12_01")
    game.loadSavedGame("12_01")
    local points = {{265.66, 505.74}, {518.23, 138.98}, {265.66, 505.74}}
    -- Loading frames can run much faster than battle frames.
    local phase, target, previous = 0, 1, nil
    local progress = os.time()
    while true do
        console.waitFrames(5)
        local clock, map = wto.airClock()
        if (previous and not clock) or (clock and (map ~= 1 or (previous and clock < previous))) then
            log("cancelled: map changed")
            return
        end
        if clock ~= previous then
            progress = os.time()
        elseif os.difftime(os.time(), progress) >= 240 then
            log("cancelled: simulation stopped")
            return
        end
        previous = clock
        if clock and clock >= target then
            phase = phase + 1
            local point = points[phase]
            if not point then
                log("complete")
                game.exit()
                return
            end
            game.setCameraPos(point[1], point[2])
            log("view " .. phase .. " at " .. clock)
            target = clock + 42
        end
    end
end
