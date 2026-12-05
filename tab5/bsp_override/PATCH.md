# Board package patch

`m5stack_tab5/` is a copy of Espressif's `espressif/m5stack_tab5` 1.3.x board package (Apache 2.0, see its LICENSE)
with one change: the display backlight PWM uses MCPWM instead of LEDC (`src/bsp_display.c`, search for "PADDY PATCH").

Why: the Tab5's ESP32-P4 is revision 1.3. On chips before revision 3, ESP-IDF 5.5 and 6.1 clear a "gamma curve"
register block on every `ledc_set_duty()`. The block does not exist on that silicon, so the store faults
("Store access fault", address 0x500d3450) and the firmware boot-loops before it draws anything.

Remove the patch when ESP-IDF handles revision 1.x LEDC again. Check by deleting the `override_path` line in
`main/idf_component.yml` and booting a Tab5.
