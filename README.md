# BrownNoise

Brown noise generator written in C++ and miniaudio. Stereo sound supported!

Brown noise (also known as Brownian or red noise) emphasizes deep, low frequencies to produce a warm, steady rumble similar to heavy rainfall or a distant waterfall. This soothing acoustic profile is easy on the ears during extended sessions, making it ideal for masking environmental distractions, maintaining focus during deep work or programming, relaxing, and promoting uninterrupted sleep.

## Voss-McCartney algo

Unlike naive white noise passed through a basic low-pass filter, the **Voss–McCartney algorithm** updates white noise sources at staggered octave intervals (every sample, every 2nd sample, every 4th sample, etc.). This creates an accurate $1/f$ (pink noise) spectral slope that, when integrated, yields a warm, deep $1/f^2$ brown noise without metallic artifacts — streamed directly to the audio device via a low-level **miniaudio** callback.

Alternatives:
- https://github.com/rafaelmardojai/blanket

<img width="752" height="537" alt="Снимок экрана_20261220_100627" src="https://github.com/user-attachments/assets/f902da77-e899-481b-a10b-7777c303b07c" />





