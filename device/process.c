
#include "process.h"
#include <linux/videodev2.h>

#ifdef DEV_DEBUG
#include "../flags/flags.h"
#endif

#include "../log/log.h"
#include "../vendor/stb_image.h"
#include "../vendor/stb_image_write.h"
#include "device.h"

#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

volatile sig_atomic_t sig_atomic = 0;
void signal_handler(int signal) { sig_atomic = signal; }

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

  for (;;) {
    if (program_should_close) {
      break;
    }
    status = device_capture(device, &buffer);

    if (status) {
      print_log(DEV_LOG_ERROR, "Capturing device %s:%d", device->path, errno);
      report_error();
      break;
    }
    count = device_buffer_write(&buffer, fd);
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
  for (;;) {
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
    if (program_should_close) {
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
    /*
     ffmpeg -f jpeg_pipe -framerate 30 -pix_fmt yuv420p -s 1280x720 -i pipe:
       -b:v 600k -c:v libx264 -f rtsp -pix_fmt yuv420p -preset ultrafast
       rtsp:10.0.0.7:8554/crow01
     */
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

int make_argv(ARGV_SPEC *spec, char *program, va_list argument_list) {
  if (!spec) {
    print_log(DEV_LOG_ERROR, "make_argv. null spec");
    return -1;
  }
  if (!spec->argv) {
    print_log(DEV_LOG_ERROR, "make_argv. null arguments");
    return -1;
  }
  if (!spec->buffer) {
    print_log(DEV_LOG_ERROR, "make_argv. null buffer");
    return -1;
  }
  if (spec->max_args < 1) {
    print_log(DEV_LOG_ERROR, "make_argv. too few arguments:%d", spec->max_args);
    return -1;
  }
  if (spec->buffer_size < 256) {
    print_log(DEV_LOG_ERROR, "make_argv. buffer size less than 256:%d",
              spec->buffer_size);
    return -1;
  }

  char **argv = spec->argv;
  char *args = spec->buffer;
  size_t max_args = spec->max_args;
  size_t buffer_size = spec->buffer_size;
  size_t buffer_index = 0;

  argv[0] = program;
  for (int i = 1; i < max_args; i++) {
    char *arg = va_arg(argument_list, char *);
    if (arg == NULL) {
      argv[i] = NULL;
      break;
    }

    assert(buffer_index < buffer_size - 2);
    size_t max_size = buffer_size - buffer_index - 1;
    char *p = strncpy(&args[buffer_index], arg, max_size);
    assert(p && p == &args[buffer_index]);
    argv[i] = p;
    buffer_index += strlen(p) + 1;
  }
  va_end(argument_list);
  return 0;
}

int run_program(char *program, ...) {
  ARGV_SPEC spec = {0};
  char *argv[RUN_MAX_ARGS] = {0};
  char buffer[RUN_MAX_ARGS_BUFFER] = {0};
  spec.argv = argv;
  spec.max_args = RUN_MAX_ARGS;
  spec.buffer = buffer;
  spec.buffer_size = RUN_MAX_ARGS_BUFFER;
  va_list argument_list;
  va_start(argument_list, program);
  int status = make_argv(&spec, program, argument_list);
  if (status) {
    print_log(DEV_LOG_ERROR, "run_program.make_argv: failed");
    return status;
  }
  va_end(argument_list);

  pid_t pid = run_program_argv(program, argv);
  if (pid < 0) {
    return -1;
  }

  return end_system_process(pid, 2);
}

int run_program_argv(char *program, char **argv) {
  pid_t child = fork();
  if (child < 0) {
    print_log(DEV_LOG_ERROR, "run_system_command: fork");
    report_error();
    return -1;
  }

  if (child == 0) {

    int status = execvp(program, argv);
    if (status) {
      print_log(DEV_LOG_ERROR, "run_system_command: program=%s, status=%d",
                program, status);
      report_error();
      exit(1);
    }
#ifdef DEV_DEBUG
    print_log(DEV_LOG_INFO, "run_system_command: command succeeded %s:%d",
              program, status);
#endif
    exit(0);
  }
  return child;
}

int end_system_process(int pid, unsigned long ms) {
  int status = 0;
  for (;;) {
    usleep(CLOCKS_PER_SEC / (ms * 1000)); // 2ms
    if (waitpid(pid, &status, 0) < 0) {
      print_log(DEV_LOG_WARN, "run_system_command: program already done");
    } else {
      print_log(DEV_LOG_INFO, "run_system_command: program is done");
    }

    if (WIFSIGNALED(status) &&
        (WTERMSIG(status) == SIGINT || WTERMSIG(status) == SIGQUIT)) {
      print_log(DEV_LOG_INFO, "run_system_command: command terminated by %s",
                strsignal(WTERMSIG(status)));
    }

    if (WIFEXITED(status)) {
      int exit_status = WEXITSTATUS(status);
      if (exit_status == 0) {
        return 0;
      } else {
        print_log(DEV_LOG_INFO,
                  "run_system_command: command exited with code %d",
                  exit_status);
      }

      return -1;
    }

    break;
  }
  return -1;
}

static char *device_location = "/dev";

// returns non zero if selected
int device_selector(const struct dirent *entry) {
  char filename[256 * 2] = {0};
  snprintf(filename, sizeof(filename) - 1, "%s/%s", device_location,
           entry->d_name);

#ifdef DEV_DEBUG
  if (*flag_verbose)
    print_log(DEV_LOG_INFO, "%s", filename);
#endif

  struct stat device_stat = {0};
  int status = stat(filename, &device_stat);
  if (status) {
#ifdef DEV_DEBUG
    if (*flag_verbose)
      print_log(DEV_LOG_WARN, "device_selector.stat %s", filename);
    if (*flag_verbose)
      report_error();
#endif
    return 0;
  }

  if ((device_stat.st_mode & S_IFMT) == S_IFDIR) {
#ifdef DEV_DEBUG
    if (*flag_verbose)
      print_log(DEV_DEBUG, "device_selector folder selected %s", entry->d_name);
#endif
    // return 1;
    return 0;
  }
  // device number if a device
  int major = device_stat.st_rdev >> 8;
  if (major != 81) {
#ifdef DEV_DEBUG
    if (*flag_verbose)
      print_log(DEV_LOG_WARN, "device_selector.major != 81 %s", entry->d_name);
#endif
    return 0;
  }
  // int minor = device_stat.st_rdev & 0xff;

  int fd = open(filename, O_RDWR | O_CLOEXEC, 0);
  if (fd < 0) {
#ifdef DEV_DEBUG
    if (*flag_verbose)
      print_log(DEV_LOG_WARN, "device_selector.open %s", entry->d_name);
#endif
    return 0;
  }

  status = fstat(fd, &device_stat);
  if (status) {
#ifdef DEV_DEBUG
    if (*flag_verbose)
      report_error();
#endif
    close(fd);
    return 0;
  }
  major = device_stat.st_rdev >> 8;
  if ((device_stat.st_mode & S_IFCHR) == 0) {
#ifdef DEV_DEBUG
    if (*flag_verbose)
      print_log(DEV_LOG_WARN, "device_selector.S_IFCHR %s", entry->d_name);
#endif
    close(fd);
    return 0;
  }

  struct v4l2_capability capability = {0};
  status = ioctl(fd, VIDIOC_QUERYCAP, &capability);
  if (status) {
#ifdef DEV_DEBUG
    if (*flag_verbose)
      print_log(DEV_LOG_WARN, "device_selector.VIDIOC_QUERYCAP %s",
                entry->d_name);
    if (*flag_verbose)
      report_error();
#endif
    close(fd);
    return 0;
  }

  int32_t caps = capability.capabilities;
  if (caps & V4L2_CAP_DEVICE_CAPS) {
    caps = capability.device_caps;
  }

  if ((caps & V4L2_CAP_VIDEO_CAPTURE) == 0) {
#ifdef DEV_DEBUG
    if (*flag_verbose)
      print_log(DEV_LOG_WARN, "device_selector.V4L2_CAP_VIDEO_CAPTURE %s",
                entry->d_name);
#endif
    close(fd);
    return 0;
  }

  close(fd);
  return 1;
}

int scan_devices_dir(const char *location, struct dirent ***namelist) {

  int entry_count = scandir(location, namelist, device_selector, alphasort);
  if (entry_count < 0) {
    print_log(DEV_LOG_ERROR, "scan_devices_dir.scandir failed");
    report_error();
    return 0;
  }
  return entry_count;
}

int find_devices_shallow(DeviceInfo info[], size_t info_count) {
  if (info == NULL) {
    print_log(DEV_LOG_ERROR,
              "find_devices info not specified (NULL)") return -1;
  }
  if (info_count < 1) {
    print_log(DEV_LOG_ERROR, "find_devices info_count is less than one");
    return -1;
  }

  struct dirent **namelist = NULL;
  // const size_t depth_max = 3;
  // size_t stack_index = 0;
  size_t device_count = 0;
  int entry_count = 0;
  char *current_location = device_location;

  // for (int depth = 0; depth < depth_max; depth++) {
  entry_count = scan_devices_dir(current_location, &namelist);
  if (entry_count == 0) {
    print_log(DEV_LOG_WARN, "find_devices.scan_devices_dir no cameras found");
    free(namelist);
    return 0;
  }

  device_count = entry_count;
  if (entry_count > info_count) {
    print_log(DEV_LOG_WARN, "find_devices.cameras found %d exceeds capacity %d",
              entry_count, info);
    device_count = info_count;
  }

  for (int i = 0; i < device_count; i++) {
    struct dirent *entry = namelist[i];
    char pathname[256 * 2] = {0};
    snprintf(pathname, sizeof(pathname) - 1, "%s/%s", device_location,
             entry->d_name);

    int fd = open(pathname, O_RDONLY);
    if (fd == -1) {
      print_log(DEV_LOG_ERROR, "find_devices.open open %s", pathname);
      report_error();
      continue;
    }

    strncpy(info[i].path, pathname, sizeof(info[i].path) - 1);
    int status = device_info(fd, &info[i]);
    if (status) {
      print_log(DEV_LOG_INFO, "%s", info[i].path);
      print_log(DEV_LOG_WARN, "device %s is not a camera", entry->d_name);
      close(fd);
      continue;
    }

    print_log(DEV_LOG_INFO, "%s", info[i].path);
    print_log(DEV_LOG_INFO, "device a camera: %d", info[i].is_camera);
    print_log(DEV_LOG_INFO, "name:            %s", info[i].name);
    print_log(DEV_LOG_INFO, "driver_name:     %s", info[i].driver_name);
    print_log(DEV_LOG_INFO, "driver_version:  %d.%d.%d",
              info[i].driver_version[0], info[i].driver_version[1],
              info[i].driver_version[2]);

    DeviceControls device_controls;
    status = get_controls(fd, &device_controls);
    if (status) {
      print_log(DEV_LOG_ERROR, "find_devices.get_controls %s", pathname);
      close(fd);
      continue;
    }

    print_log(DEV_LOG_INFO, "available controls:");
    for (int i = 0; i < device_controls.size; i++) {
      struct v4l2_queryctrl *query_ctrl = &device_controls.controls[i];
      struct v4l2_control ctrl = {.id = query_ctrl->id, .value = -1};
      status = ioctl(fd, VIDIOC_G_CTRL, &ctrl);
      if (status) {
#ifdef DEV_DEBUG
        report_error();
        print_log(DEV_LOG_INFO, "\tcurrent value is unknown");
#endif
      }
      print_log(
          DEV_LOG_INFO,
          "\t%s id=%d value=%d, minimum=%d, maximum=%d, step=%d, default=%d",
          query_ctrl->name, query_ctrl->id, ctrl.value, query_ctrl->minimum,
          query_ctrl->maximum, query_ctrl->step, query_ctrl->default_value);
    }
    print_log(DEV_LOG_INFO, "\n\n");
    close(fd);
  }

  for (int i = 0; i < entry_count; i++) {
    free(namelist[i]);
  }
  free(namelist);

  // }
  return device_count;
}
