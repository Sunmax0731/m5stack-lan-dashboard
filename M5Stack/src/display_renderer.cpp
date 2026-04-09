#include "display_renderer.h"

#include <M5Unified.h>

namespace DisplayRenderer {

void drawScreen(const ScreenModel& model) {
  M5.Display.startWrite();
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_GREENYELLOW, TFT_BLACK);
  M5.Display.setTextSize(2);
  M5.Display.setCursor(8, 8);
  M5.Display.println(model.title);
  M5.Display.println("");
  M5.Display.println(model.status_line);
  M5.Display.println(model.calibration_line);
  M5.Display.println("");
  M5.Display.println(model.accel_line_1);
  M5.Display.println(model.accel_line_2);
  M5.Display.println("");
  M5.Display.println(model.gyro_line_1);
  M5.Display.println(model.gyro_line_2);
  M5.Display.println("");
  M5.Display.println(model.footer_line);
  M5.Display.endWrite();
}

}  // namespace DisplayRenderer
