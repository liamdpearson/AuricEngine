local deathscreen
local winscreen

local playerScript
local glockScript

function start()
    player = find.obj("player")
    playerScript = player:getScript()

    glock = find.obj("glock")
    glockScript = glock:getScript()

    deathscreen = find.ui("deathscreen")
    winscreen = find.ui("winscreen")
end

function update(deltaTime)
    if playerScript.getHealth() <= 0 then
        deathscreen.draw = true
        if input.keyPressed(key.R) then
            swapScene("assets/scenes/scene1.json");
        end
    end

    if glockScript.checkAllDead() == true then
        winscreen.draw = true
        if input.keyPressed(key.R) then
            swapScene("assets/scenes/scene1.json");
        end
    end
end
