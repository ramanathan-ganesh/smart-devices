# Smart Home Devices

Here are some devices that I made and improved over many years. They are not the regular temperature-sensor-on-the-web kind. Each has an (hopefully) interesting problem to solve. I have tried to create the descriptions and the code in such a manner that you can reuse it. Have fun!

## The Projects in Brief


## Sensor Bear
(Frankly, this is in a way the temperature-sensor-on-the-web kind I was snooty about. But it is bit massive and I refined the design a lot and this thing has been now running flawlessly for the past 10 years. So I thought is worth it.)

I wanted to make a single unit with all possible sensors that I can lay my hand on and one which collects data in privacy-safe way to help me analyze the conditions in my living room and suggest changes to make things more healthier and comfortable. The compactly built board consists of temperature, humdity, pressure, co2, no2, h2, co, light, sound level, dust (pm 2.5, pm10) sensors and an oled display and three (red, green, orange) LEDs. Orginally I wanted to house this in a bear-like toy, but then I did not want to creep out my guests and ditched that to it being a purely nerdy looking PCB on a wooden board. The analysis part itself (10 years back) was bunch of neural networks, but I think now I should try out some foundational models.

## Bed-side Sensor
I wanted something that would adaptively and smoothly switch on off my bedroom lights without me having to reach out for a switch. I also wanted it to monitor my sleep quality and decide on the most opurtune moment to fade in the lamp to wake me up. And since my pseudo-scientific hypothesis was that the quality of sleep is linked to comfort conditions, I have co2, temperature, and humidity monitoring. There is a also a very sensitive PIR that detects movements and I do some on-board metrics of how much I tossed and turned. Its been around for about 8 years now, and I like it.

## Flipclock
I had this rather pointless idea of buying a broken flipclock and restoring it. Turned out that the clock was electro-mechanical with terribly fatigued main spring. I am not good at clockworks. So decided to dissect out the tick-tocking part out and replace it with a stepper motor. Sounds easy right? The reason why makers dont make it to upper management is that they are too steeped in problems of their invention.

## Toilet Ventilation
What happens when you find a really nice Emb Papst centrifugal fan that blows hell lot of air while making hardly any noise? Given all that air quality and gas sensors lying around, its no surprise where in a home it would fit nicely.

## Power Monitor
You get these cute little INAxx power/voltage monitoring board right? Why not a totally professional grade power monitoring tool?

## Heat Monitor
You will be surprised what monitoring two temperatures in your home reveals about your habits.



