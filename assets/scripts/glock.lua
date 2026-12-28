local ammo
local ammoIndicator
local rig
local zombies = {}

local bulletHoleDecalTex
local bloodsplatterDecalTex

local playerScript

function start()
    rig = self:getRig()
    rig:setAnim(0)
    ammo = 17
    ammoIndicator = find.ui("ammo")

    cam = find.obj("camera"):getCamera()
    for _, z in ipairs(find.allWithTag("zombie")) do
        table.insert(zombies, { obj = z, capsule = z:getCapsuleCollider(), script = z:getScript() })
    end

    bulletHoleDecalTex = decal.createTexture("assets/decals/bullethole.png", false)
    bloodsplatterDecalTex = decal.createTexture("assets/decals/bloodsplatter.png", false)

    player = find.obj("player")
    playerScript = player:getScript()
end

function checkAllDead()
    return next(zombies) == nil
end

local function shoot()
    local origin = cam.pos
    local dir = cam.front:normalized()

    local closestDist = 100
    local closestZombie

    for _, z in ipairs(zombies) do
        local d = raycast.hitCapsule(origin, dir, 100, z.capsule)
        if d > 0.0 then
            if d < closestDist then
                closestDist = d
                closestZombie = z
            end
        end
    end

    hit = raycast.hit(origin, dir, 100)

    if hit then
        if hit.dist - closestDist < 3 and closestZombie ~= nil then
            decal.spawnDecal(hit, bulletHoleDecalTex, 0.1, 0.1, 0.01, true)
            decal.spawnDecal(hit, bloodsplatterDecalTex, 1.75, 1.75, 0.01, true)
        else 
            decal.spawnDecal(hit, bulletHoleDecalTex, 0.1, 0.1, 0.01, true)
        end
    end

    if closestZombie ~= nil then
        if not raycast.occluded(origin, dir, closestDist) then
            closestZombie.script.hit()
        end
    end
end

function update(deltaTime)
    if playerScript.getHealth() <= 0 then
        return
    end
    remove = {}

    for i, z in ipairs(zombies) do
        if z.script.getHealth() <= 0 then
            table.insert(remove, i)
        end
    end

    for i, v in ipairs(remove) do
        table.remove(zombies, v)
    end

    if input.mousePressed(mouse.LEFT) and rig.currentAnim ~= 5 then
        if ammo > 1 then
            rig:setAnim(2, 0.01, 0)
            ammo = ammo - 1
            playSound2D("assets/sounds/gunshot.mp3", 1.0)
            shoot()
        elseif ammo == 1 then
            rig:setAnim(3, 0.01, 1)
            ammo = ammo - 1
            playSound2D("assets/sounds/gunshot.mp3", 1.0)
            shoot()
        else
            rig:setAnim(4, 0.05, 1)
            playSound2D("assets/sounds/noammo.wav", 0.3)
        end
    end

    if input.keyPressed(key.R) and rig.currentAnim ~= 5 then
        rig:setAnim(5, 0.05, 0)
        ammo = 17
        playSound2D("assets/sounds/reload.mp3", 0.3)

    end

    ammoIndicator.text = tostring(ammo)
end
