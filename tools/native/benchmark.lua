-- Temporary basis/userexec.lua. Only the dedicated command line arms it.
if not string.find(" " .. console.getCommandLine() .. " ", "%s%-%-wtobench%s") then return end
if not wto or not wto.status() then return end

local motion, reload, checkpoint = false, false, "12_01"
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
    log("load " .. checkpoint)
    game.loadSavedGame(checkpoint)
    if reload then
        local start, timeout = nil, os.time()
        while true do
            console.waitFrames(5)
            local seconds, map = wto.airClock()
            if seconds and map ~= 1 then
                log("cancelled: unexpected map")
                return
            end
            if seconds then
                start = start or seconds
                if seconds >= start + 12 then break end
            end
            if os.difftime(os.time(), timeout) >= 240 then
                log("cancelled: first load stalled")
                game.exit()
                return
            end
        end
        if not wto.benchmarkLoad() then
            log("cancelled: second prompt unavailable")
            game.exit()
            return
        end
        log("reload " .. checkpoint)
        game.loadSavedGame(checkpoint)
    end
    local expected = reload and 2 or 1
    local archive = checkpoint ~= "12_01"
    local points = {{265.66, 505.74}, {518.23, 138.98}, {265.66, 505.74}}
    -- Loading frames can run much faster than battle frames.
    local phase, target, previous = 0, 1, nil
    local progress = os.time()
    while true do
        console.waitFrames(motion and phase > 0 and 1 or 5)
        local clock, map = wto.airClock()
        if reload and not previous and map == 1 then clock = nil end
        if (previous and not clock) or (clock and (map ~= expected or (previous and clock < previous))) then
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
            if not point or (archive and phase > 1) then
                log("complete")
                game.exit()
                return
            end
            if not archive and not motion then game.setCameraPos(point[1], point[2]) end
            log("view " .. phase .. " at " .. clock)
            target = clock + (archive and 35 or 42)
        end
        if motion and phase > 0 then
            -- One round trip per view. The stock autoexec.lua uses zoom limits 200..400.
            local t = 1 - math.abs(target - clock - 21) / 21
            local center = points[phase]
            game.setCameraPos(center[1] + 80*t - 40, center[2] + 40*t - 20)
            local zoom = 205 + 180*t
            game.setCameraProperties(zoom, zoom + 10)
        end
    end
end
