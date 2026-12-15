#include <FtdiBridge.h>
#include "Page.h"

void setup() { FtdiBridge::begin(page, 57600, false); }
void loop() { FtdiBridge::loop(); }
