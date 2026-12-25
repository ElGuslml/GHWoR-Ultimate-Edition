/* Names libSceMouse's imports for the linker (the SDK has no stub of it): src/ps5/ps5_keyboard.cpp. */
int sceMouseInit(void) { return 0; }
int sceMouseOpen(int user, int type, int index, void* param) { return 0; }
int sceMouseRead(int handle, void* data, int count) { return 0; }
