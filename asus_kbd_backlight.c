// SPDX-License-Identifier: GPL-2.0
/* ASUS E510MAB keyboard-backlight workaround for a false GLKB capability bit. */

#include <linux/acpi.h>
#include <linux/dmi.h>
#include <linux/errno.h>
#include <linux/init.h>
#include <linux/leds.h>
#include <linux/module.h>

#define DRIVER_NAME "asus_kbd_backlight"
#define EC_PATH "\\_SB.PCI0.SBRG.EC0"

static acpi_handle ec_handle;

/* GPL-exported by the ACPI EC core, but declared in its internal header. */
struct acpi_ec;
typedef int (*acpi_ec_query_func)(void *data);
extern struct acpi_ec *first_ec;
extern int acpi_ec_add_query_handler(struct acpi_ec *ec, u8 query_bit,
				     acpi_handle handle,
				     acpi_ec_query_func func, void *data);
extern void acpi_ec_remove_query_handler(struct acpi_ec *ec, u8 query_bit);

#define KBD_QUERY_DOWN 0x0c
#define KBD_QUERY_UP   0x0d

static int evaluate_one_arg(const char *method, u64 value, u64 *result)
{
	union acpi_object argument = {
		.integer = {
			.type = ACPI_TYPE_INTEGER,
			.value = value,
		},
	};
	struct acpi_object_list arguments = {
		.count = 1,
		.pointer = &argument,
	};
	unsigned long long output = 0;
	acpi_status status;

	status = acpi_evaluate_integer(ec_handle, (acpi_string)method,
				       &arguments, &output);
	if (ACPI_FAILURE(status)) {
		pr_err(DRIVER_NAME ": %s failed: %s\n", method,
		       acpi_format_exception(status));
		return -EIO;
	}

	if (result)
		*result = output;
	return 0;
}

static int kbd_set(struct led_classdev *led, enum led_brightness brightness)
{
	u64 result;
	int error;

	if (brightness > 3)
		return -EINVAL;

	/* Bit 7 enables output; bits 0-6 contain the firmware level. */
	error = evaluate_one_arg("SLKB", 0x80 | brightness, &result);
	if (error)
		return error;
	if (result != 1)
		return -EIO;

	return 0;
}

static enum led_brightness kbd_get(struct led_classdev *led)
{
	u64 level;

	if (evaluate_one_arg("GLKB", 2, &level) || level > 3)
		return LED_OFF;
	return level;
}

static struct led_classdev kbd_led = {
	.name = "asus::kbd_backlight",
	.max_brightness = 3,
	.brightness_set_blocking = kbd_set,
	.brightness_get = kbd_get,
	.flags = LED_CORE_SUSPENDRESUME,
};

static int kbd_hotkey(void *data)
{
	enum led_brightness current_level = kbd_get(&kbd_led);
	enum led_brightness next = (current_level + 1) % 4;

	led_set_brightness(&kbd_led, next);
	pr_debug(DRIVER_NAME ": EC query cycled brightness %u -> %u\n",
		 current_level, next);
	return 0;
}

static const struct dmi_system_id supported_systems[] = {
	{
		.ident = "ASUS E510MAB with backlit keyboard",
		.matches = {
			DMI_MATCH(DMI_SYS_VENDOR, "ASUSTeK COMPUTER INC."),
			DMI_MATCH(DMI_BOARD_NAME, "E510MAB"),
		},
	},
	{}
};

static int __init asus_kbd_backlight_init(void)
{
	u64 capability = 0;
	acpi_status status;
	int error;

	if (!dmi_check_system(supported_systems))
		return -ENODEV;

	status = acpi_get_handle(NULL, EC_PATH, &ec_handle);
	if (ACPI_FAILURE(status)) {
		pr_err(DRIVER_NAME ": cannot find %s: %s\n", EC_PATH,
		       acpi_format_exception(status));
		return -ENODEV;
	}

	evaluate_one_arg("GLKB", 1, &capability);
	if (!capability)
		pr_info(DRIVER_NAME ": overriding false GLKB capability response\n");

	error = led_classdev_register(NULL, &kbd_led);
	if (error)
		return error;

	/* The firmware leaves the backlight off after boot; default it to max. */
	error = kbd_set(&kbd_led, kbd_led.max_brightness);
	if (error) {
		pr_err(DRIVER_NAME ": failed to set initial brightness to maximum\n");
		goto unregister_led;
	}

	if (!first_ec) {
		error = -ENODEV;
		goto unregister_led;
	}

	error = acpi_ec_add_query_handler(first_ec, KBD_QUERY_DOWN, NULL,
					  kbd_hotkey, NULL);
	if (error)
		goto unregister_led;

	error = acpi_ec_add_query_handler(first_ec, KBD_QUERY_UP, NULL,
					  kbd_hotkey, NULL);
	if (error)
		goto remove_down_handler;

	pr_info(DRIVER_NAME ": registered %s and EC queries 0x0c/0x0d\n",
		kbd_led.name);
	return 0;

remove_down_handler:
	acpi_ec_remove_query_handler(first_ec, KBD_QUERY_DOWN);
unregister_led:
	led_classdev_unregister(&kbd_led);
	return error;
}

static void __exit asus_kbd_backlight_exit(void)
{
	acpi_ec_remove_query_handler(first_ec, KBD_QUERY_UP);
	acpi_ec_remove_query_handler(first_ec, KBD_QUERY_DOWN);
	led_classdev_unregister(&kbd_led);
}

module_init(asus_kbd_backlight_init);
module_exit(asus_kbd_backlight_exit);

MODULE_AUTHOR("Local diagnostic workaround");
MODULE_DESCRIPTION("ASUS E510MAB keyboard-backlight LED workaround");
MODULE_LICENSE("GPL");
MODULE_VERSION("0.1");
