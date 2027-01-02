#include "../device/process.h"
#include "../flags/flags.h"
#include "../vendor/flag.h"
#include "../log/log.h"

#define STB_IMAGE_IMPLEMENTATION
#include "../vendor/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../vendor/stb_image_write.h"

char **flag_host = NULL;
char **flag_port = NULL;
char **flag_alias = NULL;

int main(int argc, char **argv) {
  initialiaze_flags();
  flag_host = flag_str("-host", "10.0.0.7", "RTSP host address");
  flag_port = flag_str("-port", "8554", "RTSP host port");
  flag_alias = flag_str("-alias", "microscope", "RTSP alias");

  process_flags(argc, argv);
  print_flags();
  RtspHost rtsp_host = {
      .address = *flag_host,
      .port = *flag_port,
      .alias = *flag_alias,
  };

  Device device;
  int status = setup_device(&device, flag_input, *flag_virtual);
  if (status) {
    print_log(DEV_LOG_ERROR, "Failed to initialize device=%s loop=%s",
              device.path, device.loop);
    return 1;
  }

  device_handle_interrupt();
  status = device_run_ffmpeg(&device, &rtsp_host);
  if (status) {
    print_log(DEV_LOG_ERROR,
              "Failed to run ffmpeg rtsp writer %device=%s loop=%s",
              device.path, device.loop);
    teardown_device(&device);
    return 1;
  }

  teardown_device(&device);
}
