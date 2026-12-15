#include <FtdiBridge.h>
#include "Page.h"

void setup() { FtdiBridge::begin(page, 9600, true); }
void loop() { FtdiBridge::loop(); }
