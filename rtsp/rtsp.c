#include "../device/log.h"
#include "../device/process.h"
#include "../flags/flags.h"

#define STB_IMAGE_IMPLEMENTATION
#include "../vendor/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../vendor/stb_image_write.h"

int main(int argc, char **argv) {

  process_flags(argc, argv);
  print_flags();
  RtspHost rtsp_host = {
      .address = *flag_host,
      .port = *flag_port,
      .alias = *flag_alias,
  };

  Device device;
  int status = setup_device(&device, *flag_input, *flag_loop);
  if (status) {
    print_log(DEV_LOG_ERROR, "Failed to initialize device=%s loop=%s",
              device.path, device.loop);
    return 1;
  }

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
