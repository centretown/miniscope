# miniscope

A minimal microscope/camera application. WARNING! This code is under contruction/experimental and being developed by a senior citizen whose faculties are in question.

## device

A minimal and somewhat forgiving shared Video for Linux implementation. Inspired by the fact that I couldn't use my $100 microscope when it failed to open with most applications including ffmpeg and vlc. The one exception was OBS. The aforementioned applications are cornerstone. [reference](https://www.kernel.org/doc/html/latest/userspace-api/media/v4l/v4l2.html)

## flags

A shared command line argument parsing tool thanks to [tsoding's flag.h](https://github.com/tsoding/flag.h) implementation inspired by go's flags library. Tsoding's videos on twitch and youtube are a must for any aspiring developer (including me).

## loop

##### Note: for Debian distros
```
sudo apt install v4l2loopback-dkms v4l2loopback-utils
```

A runnable and minimal application that reads a physical microscope/camera (V4L2 device) and writes to a virtual camera (V4L2 loopback device). The microscope/camera is now accessible via the virtual camera to most other applications including ffmpeg, ffprobe and ffplay. Inspired by v4l2loopback and OBS.

```
cd loop
make
./loop --help
```

## rtsp

A runnable and minimal application reads a physical or virtual microscope/camera and forwards an h264 stream to an rtsp server. This is achieved by spawning an ffmpeg process with libx264 enabled. Stole a bit of code from [tsoding's musializer](https://github.com/tsoding/musializer). Thanks. I can use this application to forward streams to my [mediamtx](https://github.com/bluenviron/mediamtx) server.

```
cd rtsp
make
./rtsp --help
```

## scope

A runnable gui application. To view and control a physical or virtual microscope/camera. With help from [raylib](https://github.com/raysan5/raylib), [raygui](https://github.com/raysan5/raygui) and [stb](https://github.com/nothings/stb).

##### Note: raylib dependencies must be installed and raylib must be built and installed with jpeg support.

```
// default value in raylib/src/config.h
#define SUPPORT_FILEFORMAT_JPG      0
// change to 1
#define SUPPORT_FILEFORMAT_JPG      1
```

```
cd scope
make
./scope --help
```

## log

A shared logging mechanism.

## test

A runnable command line tool that facilitates unit testing, test driven development, system information and configuration.

```
cd test
make
./test --help
```
