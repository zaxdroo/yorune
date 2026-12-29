//! Modules to begin with: each one works as it is.

pub struct Example {
    pub name: &'static str,
    pub about: &'static str,
    pub text: &'static str,
}

pub const ALL: [Example; 8] = [
    Example { name: "Empty", about: "Just the beginning", text: r#"name MyModule
about What it does
category Misc

# This runs 20 times a second while the module is on
when tick

end
"# },
    Example { name: "High jump", about: "Settings, a key and your speed", text: r#"name PowerJump
about Jump as high as you like
category Movement

number Power 0.6 from 0.1 to 2 "How high"

when tick
  if player.ground and key("SPACE")
    player.vy = Power
  end
end
"# },
    Example { name: "Status bar", about: "Draw on the screen", text: r##"name MyStatusBar
about Your health and speed on the screen
category Visual

number Left 10 from 0 to 400
number Top 60 from 0 to 300

when draw
  speed = sqrt(player.vx * player.vx + player.vz * player.vz) * 20
  box(Left, Top, 104, 24, "black")
  box(Left + 2, Top + 14, player.health * 5, 8, "coral")
  text(Left + 4, Top + 2, "Speed {speed}", 0.8, "white")
end
"## },
    Example { name: "Fight helper", about: "Find someone and hit back", text: r#"name FightHelper
about Hits what is near while you hold the mouse
category Combat

number Range 3 from 1 to 6 "Blocks"
switch Turn off "Look at it"

when tick
  if menu or not mouse()
    stop
  end
  if near(Range) and target.hurt == 0
    if Turn
      face(target.x, target.y + 1.5, target.z)
    end
    attack()
  end
end
"# },
    Example { name: "Block alarm", about: "Look at the blocks around you", text: r#"name BlockAlarm
about Tells you when lava is under your feet
category World

number Deep 4 from 1 to 10 "Blocks down"

when tick
  found = 0
  down = 1
  repeat Deep
    if block(player.x, player.y - down, player.z) == "lava"
      found = 1
    end
    down += 1
  end
  if found and not warned
    say "Lava below you!"
  end
  warned = found
end
"# },
    Example { name: "Auto torch count", about: "Your inventory, every few seconds", text: r#"name TorchCount
about Warns you when you run out of torches
category Player

number Least 8 from 1 to 64 "Warn below"

when start
  next = 0
end

when tick
  if time > next
    next = time + 10
    if count("torch") < Least
      say "Only {count("torch")} torches left"
    end
  end
end
"# },
    Example { name: "Straight walk", about: "Change your movement keys", text: r#"name StraightWalk
about Walks and sprints by itself
category Movement

switch Sprint on

when move
  move.ahead = 1
  if Sprint
    sprint()
  end
end
"# },
    Example { name: "Offsets", about: "Read the game's memory yourself", text: r#"name MyOffsets
about Reads values with offsets
category Misc

# The Offsets page shows every value you can use here
when tick
  state = pointer(player.address + offset("Actor.state"))
  eyes = float(state + 0x4)
  hurt = int(player.address + offset("Actor.hurtTime"))

  if player.ticks % 40 == 0
    print "eyes at {eyes}, hurt {hurt}, state at {state}"
  end
end
"# },
];
