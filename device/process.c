
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include "../vendor/stb_image.h"
#include "../vendor/stb_image_write.h"

#include "device.h"
#include "../log/log.h"
#include "process.h"

volatile sig_atomic_t sig_atomic = 0;
void signal_handler(int signal) {
  print_log(DEV_LOG_INFO, "Detected signal: %s", strsignal(signal));
  sig_atomic = signal;
}

typedef enum {
  SCAN_FLAGS,
  SCAN_INPUT,
} process_state;

int setup_device(Device *device, char *path, char *loop) {
  device->path = path;
  device->loop = loop;
  print_log(DEV_LOG_INFO, "Opening device %s", device->path);
  int status = device_open(device);
  if (status) {
    return -1;
  }

  print_log(DEV_LOG_INFO, "Turning on device %s", device->path);
  status = device_turn_on(device);
  if (status) {
    device_close(device);
    return -1;
  }

  device_handle_interrupt();
  return 0;
}

void device_handle_interrupt() {
  signal(SIGINT, signal_handler);
  print_log(DEV_LOG_INFO, "Waiting for signal: %s", strsignal(SIGINT));
}

int teardown_device(Device *device) {
  print_log(DEV_LOG_INFO, "Turning off device");
  device_turn_off(device);

  print_log(DEV_LOG_INFO, "Closing device");
  device_close(device);

  return 0;
}

#define RESOLUTION_WIDTH 1280
#define RESOLUTION_HEIGHT 720
#define PIXEL_SIZE sizeof(uint32_t)
static unsigned char
    big_buffer[RESOLUTION_WIDTH * RESOLUTION_HEIGHT * PIXEL_SIZE] = {0};
static size_t big_count = 0;

static int flush_big(int fd) {
  int count = write(fd, big_buffer, big_count);
  big_count = 0;
  return count;
}

static void write_big(void *ctx, void *data, int len) {
  size_t size = (size_t)len;
  size_t count = big_count;
  big_count += size;
  assert(big_count < sizeof(big_buffer));
  if (size == 1)
    big_buffer[count] = *(char *)data;
  else
    memcpy(big_buffer + count, data, size);
  // int count = write(*(int *)(ctx), data, (size_t)len);
  // if (len > 1)
  //   print_log(LOG_INFO, "%d:%d", len, count);
}

typedef struct {
  int fd;
  DeviceBuffer *buffer;
  int width, height, channels;
} write_context;

// int error_count = 0;

int rewrite_jpeg(DeviceBuffer *buffer, int fd) {
  void *source = device_buffer_source(buffer);
  if (source == NULL) {
    print_log(DEV_LOG_ERROR, "failed to get source");
    return -1;
  }

  size_t len = device_buffer_length(buffer);
  if (len == 0) {
    return -1;
  }

  int width, height, channels;
  stbi_uc *img =
      stbi_load_from_memory(source, len, &width, &height, &channels, 0);
  if (!img) {
    print_log(DEV_LOG_ERROR, "failed to load image");
    return -1;
  }
  int status = stbi_write_jpg_to_func(write_big, big_buffer, width, height,
                                      channels, img, 100);
  if (!status) {
    print_log(DEV_LOG_ERROR, "failed to write frame");
  }
  flush_big(fd);
  stbi_image_free(img);
  return 0;
}

int device_run_loopback_write(Device *device, int rewrite) {

  int fd = open(device->loop, O_RDWR);
  if (fd == -1) {
    print_log(DEV_LOG_ERROR, "Opening device %s", device->loop);
    report_error();
    return -1;
  }

  int status = 0;
  DeviceBuffer buffer = {0};

  const int max_consecutive_errors = 3;
  int consecutive_errors = 0;
  size_t count = 0;

  for (; sig_atomic == 0;) {
    status = device_capture(device, &buffer);
    if (status) {
      print_log(DEV_LOG_ERROR, "Capturing device %s:%d", device->path, errno);
      report_error();
      break;
    }
    count = loopback_write(fd, &buffer);
    if (count > 0) {
      consecutive_errors = 0;
    } else {
      status = 1;
      consecutive_errors++;
      print_log(DEV_LOG_ERROR,
                "Error '%d' writing to device as V4L loopback %s", errno,
                device->loop);
      report_error();
      print_log(DEV_LOG_INFO,
                "Write error: '%d' may indicate that '%s' is not a V4L "
                "loopback device",
                errno, device->loop);
      if (consecutive_errors >= max_consecutive_errors) {
        print_log(DEV_LOG_INFO, "Maximum errors exceeded for %s:%d. closing...",
                  device->loop, consecutive_errors);
        break;
      }
    }
  }
  close(fd);
  return status == 0;
}

int device_run_ffmpeg(Device *device, RtspHost *host) {
  print_log(DEV_LOG_INFO, "Starting ffmpeg rtsp writer %s", device->path);
  int status, fildes[2];
  status = pipe(fildes);
  if (status) {
    print_log(DEV_LOG_ERROR, "Unable to create ffpmeg pipe");
    report_error();
    return -1;
  }

  Pipeline *pipeline = ffmpeg_start_rendering(host, 1280, 720, 30);
  if (pipeline == NULL) {
    print_log(DEV_LOG_ERROR, "device_run: ffmpeg_start_rendering failed %s",
              device->path);
    return -1;
  }

  DeviceBuffer buffer;
  for (; sig_atomic == 0;) {
    status = device_capture(device, &buffer);
    if (status) {
      print_log(DEV_LOG_ERROR, "Capturing device %s", device->path);
      report_error();
      break;
    }
    status = ffmpeg_write(pipeline, &buffer);
    if (status == 0) {
      print_log(DEV_LOG_ERROR, "ffmpeg_write%s", device->path);
      report_error();
      break;
    }
  }

  status = ffmpeg_end_rendering(pipeline, 0);
  if (status) {
    print_log(DEV_LOG_ERROR, "End ffmpeg rendering %s", device->path);
    report_error();
  }
  return 0;
}

static const uint16_t EOI = 0xd9ff;
static const unsigned short fillBits[] = {0x7F, 7};
static const int pixel_size = 24;

int write_jpg_bits(int fd, int count) {
  int remainder = count % (pixel_size * 16);
  for (int i = 0; i < remainder; i++) {
    if (-1 == write(fd, &fillBits[0], sizeof(fillBits[0]))) {
      remainder = i;
      break;
    }
  }
  return remainder;
}

size_t ffmpeg_write(Pipeline *pipeline, DeviceBuffer *buffer) {
  size_t count = device_buffer_write(buffer, pipeline->pipe);
  if (count > 0) {
    count += write_jpg_bits(pipeline->pipe, count - sizeof(EOI));
    int count_eoi = write(pipeline->pipe, &EOI, sizeof(EOI));
    if (count_eoi > 0)
      count += count_eoi;
  }
  return count;
}

Pipeline *ffmpeg_start_rendering(RtspHost *host, size_t width, size_t height,
                                 size_t fps) {
  print_log(DEV_LOG_INFO, "Starting ffmpeg rtsp writer %s:%s/%s", host->address,
            host->port, host->alias);
  int pipefd[2];
  if (pipe(pipefd) < 0) {
    print_log(DEV_LOG_ERROR, "FFMPEG: Could not create a pipe %s",
              strerror(errno));
    return NULL;
  }

  pid_t child = fork();
  if (child < 0) {
    print_log(DEV_LOG_ERROR, "FFMPEG: could not fork a child: %s",
              strerror(errno));
    return NULL;
  }

  if (child == 0) {
    if (dup2(pipefd[PIPE_LINE_READ], STDIN_FILENO) < 0) {
      print_log(DEV_LOG_ERROR,
                "FFMPEG CHILD: could not reopen read end of pipe as stdin: %s",
                strerror(errno));
      return NULL;
    }
    close(pipefd[PIPE_LINE_WRITE]);

    char resolution[64];
    snprintf(resolution, sizeof(resolution), "%zux%zu", width, height);
    char framerate[64];
    snprintf(framerate, sizeof(framerate), "%zu", fps);
    char outName[128];
    snprintf(outName, sizeof(outName), "rtsp:%s:%s/%s", host->address,
             host->port, host->alias);

    // ffmpeg -f jpeg_pipe -framerate 30 -pix_fmt yuv420p -s 1280x720 -i pipe:
    // -b:v 600k -c:v libx264 -f rtsp -pix_fmt yuv420p -preset ultrafast
    // rtsp:10.0.0.7:8554/crow01
    //
    int status = execlp("ffmpeg", "ffmpeg",      //
                        "-hide_banner",          //
                        "-loglevel", "error",    //
                        "-f", "jpeg_pipe",       //
                        "-pix_fmt", "yuv420p",   //
                        "-s", resolution,        //
                        "-framerate", framerate, //
                        "-i", "-",               //

                        "-c:v", "libx264",      //
                        "-pix_fmt", "yuv420p",  //
                        "-preset", "ultrafast", //
                        "-b:v", "600k",         //
                        "-f", "rtsp", outName, NULL);
    if (status < 0) {
      print_log(DEV_LOG_ERROR,
                "FFMPEG CHILD: could not run ffmpeg as a child process: %s",
                strerror(errno));
      exit(1);
    }
    exit(0);
  }

  Pipeline *pipeline = malloc(sizeof(Pipeline));
  pipeline->pid = child;
  pipeline->pipe = pipefd[PIPE_LINE_WRITE];
  return pipeline;
}

int ffmpeg_end_rendering(Pipeline *pipeline, int cancel) {
  print_log(DEV_LOG_INFO, "Stopping ffmpeg rtsp writer");
  int pipe = pipeline->pipe;
  pid_t pid = pipeline->pid;

  free(pipeline);
  if (close(pipe) < 0) {
    print_log(
        DEV_LOG_WARN,
        "FFMPEG: could not close write end of the pipe on the parent's end: %s",
        strerror(errno));
  }

  if (cancel)
    kill(pid, SIGKILL);
  int i = 0;
  for (; i < 10; i++) {
    int wstatus = 0;
    if (waitpid(pid, &wstatus, 0) < 0) {
      print_log(DEV_LOG_WARN,
                "FFMPEG: could not wait for ffmpeg child process to finish: %s",
                strerror(errno));
      return 0;
    }

    if (WIFEXITED(wstatus)) {
      int exit_status = WEXITSTATUS(wstatus);
      if (exit_status != 0) {
        print_log(DEV_LOG_INFO, "FFMPEG: ffmpeg exited with code %d",
                  exit_status);
        return 0;
      }
    }

    if (WIFSIGNALED(wstatus)) {
      print_log(DEV_LOG_INFO, "FFMPEG: ffmpeg got terminated by %s",
                strsignal(WTERMSIG(wstatus)));
      return 0;
    }
  }

  print_log(DEV_LOG_ERROR, "FFMPEG: ffmpeg retry limit exceeded %d", i);
  return -1;
}

int device_check_loop_back(const char *path) {
  // int fd = open(path, O_RDWR);
  // if (fd == -1) {
  //   return -1;
  // }
  return 0;
}
