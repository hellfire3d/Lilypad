
# Lilypad

ribbit

**Lilypad** (name pending?) is an experimental PC [source](https://github.com/HighwayFrogs/frogger-psx) port of [Frogger: He's Back](https://en.wikipedia.org/wiki/Frogger_%281997_video_game%29), except the entire game has been reworked into a new, extremely modular engine that permits editing pretty much everything. And I mean everything.

## What is this?
Lilypad works the Frogger engine into an elegant editor, inspired by ~~stolen from~~ [2007 ROBLOX](https://github.com/OpenRBX-org/OpenRBX), that drives the entire game.

Every piece of game logic from the UI down to how the enemies work has been converted into Lua 5.1 scripts that reside within each level. Because the entire game's logic is built into the level itself, it opens the door for lots of fun modding opportunities, and opportunities to write completely new games using the Frogger engine.

I suppose what this really is is a game engine that happens to be running Frogger within it, sort of.

## Why?
A while ago, earlier this year, I decided I wanted to create some mods for Frogger. Just for fun. So I started putting together a PC source port of the game. Once it was mostly playable I ported in [Crash Bandicoot](https://www.youtube.com/watch?v=Un9L4hVA3qg)'s movement and UI and replaced all the flies with crates, and ported the [3D Frog Frenzy](https://www.youtube.com/watch?v=hDsHdH8I5Wc) levels in. But the issue with these mods is that they were modifying the game code itself. So the source tree was this horrible pile of half baked mods on top of a half baked source port.

I have other ideas I want to do in the Frogger engine, so I figure having a better editor to do it in where these mods can exist simply because I scripted them into the level would be nice to have. Plus imagine the possibility of a Frogger roguelike. Isn't that sick?! 

## Features

 - All levels, models, textures, sprites and assets have been converted to easily modifiable formats. The Lilypad Studio editor allows you to open .ffs (which is derived from FrogLord's .ffs format). I don't think FrogLord .ffs files will work here at all.
  - Interpolated graphics and animations.
  - Scalable resolution.
  - Ambient Occlusion and soft shadows. (I do not care about other graphical enhancements. This is a low poly game, therefore I am keeping it low poly, okay? Grow a pair and appreciate art.)
  - Lots of different classes such as billboard sprites.
  - Geometry and grid editors.


## AI Disclaimer
Yep, this was made with the assistance of GPT 6.3 Astra. Get your groans out of the way because I actually agree with you. I did this as a response to multiple people in the Highway Frogs Discord server vibe coding "definitive" PC ports / "recomps" of Frogger who have absolutely zero taste (sorry) and do not respect the original game or what it strove to do on a technical level. They inspired me to do the same thing except humble enough to say that this is kind of dogshit and the underlying code is probably total dogshit, but at least I care about the code that drives one of the most important video games I've ever played. You can probably do the same thing pretty easily if you throw $100 at Scam Altman and wait some time for some data center to destroy the planet a little.

I firmly believe you cannot simply yell at an LLM to go ahead and create the project you want without any grasp on what's going on under the hood. When you do that, you end up with the most shallow, most empty, disgusting excuse for software imaginable. You can throw a million features you want in there, but it just goes to show that you are an unfocused, absolute failure of a creative and this is what happens when we give stupid people the ability to code whatever they want. I'd like to think I'm not like other girls, but you probably think I'm a hypocrite, and frankly, you're right. Oh well.

So, take what you will with this. I'm not trying to front like this is the next coming of Frogger Christ. This is a shitty program I put together over a few hours just to see how fun the output would be. I think it's pretty fun, so I'm publishing it on github. I'm not going to give you a shitty fucking trailer where I suck my own cock over the features that took Chat GPT 2 seconds to write. You get what you get. Have fun or don't.

Fuck AI.



