// SPDX-License-Identifier: BSD-3-Clause OR GPL-2.0
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/acpi.h>
#include <linux/leds.h>
#include <linux/mutex.h>

#define HPWMI_BIOS_GUID "5FB7F034-2C63-45E9-BE91-3D44E2C707E4"
#define HPWMI_LED_CMD   0x0002000E
#define HPWMI_LED_TYPE  0x00000002
#define HPWMI_MAGIC 0x55434553 /* "SECU" */

#define LED_MASK_ANSWER 0x01
#define LED_MASK_DECLINE 0x02
#define LED_MASK_SHARE 0x04

struct bios_args {
	u32 signature;
	u32 command;
	u32 commandtype;
	u32 datasize;
	u8 data[128];
} __packed;

struct bios_return {
	u32 sigpass;
	u32 return_code;
};

static DEFINE_MUTEX(hp_led_lock);

static int hp_wmi_set_collab_led(u8 mask, u8 state)
{
	struct bios_args args = {
		.signature = HPWMI_MAGIC,
		.command = HPWMI_LED_CMD,
		.commandtype = HPWMI_LED_TYPE,
		.datasize = 3,
	};
	struct acpi_buffer input = { sizeof(args), &args };
	struct acpi_buffer output = { ACPI_ALLOCATE_BUFFER, NULL };
	union acpi_object *obj;
	struct bios_return *ret_data;
	acpi_status status;
	int ret = 0;

	args.data[0] = mask;
	args.data[1] = state;
	args.data[2] = 0;

	mutex_lock(&hp_led_lock);
	status = wmi_evaluate_method(HPWMI_BIOS_GUID, 0, 0x01, &input, &output);
	if (ACPI_FAILURE(status)) {
		ret = -EIO;
		goto out;
	}

	obj = output.pointer;
	if (!obj || obj->type != ACPI_TYPE_BUFFER ||
	    obj->buffer.length < sizeof(*ret_data)) {
		ret = -EIO;
	} else {
		ret_data = (struct bios_return *)obj->buffer.pointer;
		if (ret_data->return_code != 0) {
			ret = -EINVAL;
		}
	}
	kfree(obj);
out:
	mutex_unlock(&hp_led_lock);
	return ret;
}

static int answer_led_set(struct led_classdev *cdev, enum led_brightness val)
{
	return hp_wmi_set_collab_led(LED_MASK_ANSWER, val ? 1 : 0);
}

static int decline_led_set(struct led_classdev *cdev, enum led_brightness val)
{
	return hp_wmi_set_collab_led(LED_MASK_DECLINE, val ? 1 : 0);
}

static int share_led_set(struct led_classdev *cdev, enum led_brightness val)
{
	return hp_wmi_set_collab_led(LED_MASK_SHARE, val ? 1 : 0);
}

static struct led_classdev answer_led = {
	.name = "hp::call_answer",
	.max_brightness = 1,
	.brightness_set_blocking = answer_led_set,
};

static struct led_classdev decline_led = {
	.name = "hp::call_decline",
	.max_brightness = 1,
	.brightness_set_blocking = decline_led_set,
};

static struct led_classdev share_led = {
	.name = "hp::share_present",
	.max_brightness = 1,
	.brightness_set_blocking = share_led_set,
};

static int __init hp_collab_leds_init(void)
{
	int ret;

	if (!wmi_has_guid(HPWMI_BIOS_GUID)) {
		return -ENODEV;
	}

	/* Turn all 3 LEDs off cleanly at startup */
	hp_wmi_set_collab_led( (LED_MASK_ANSWER | LED_MASK_DECLINE | LED_MASK_SHARE) , 0);

	ret = led_classdev_register(NULL, &answer_led);
	if (ret) {
		return ret;
	}

	ret = led_classdev_register(NULL, &decline_led);
	if (ret)
		goto err_decline;

	ret = led_classdev_register(NULL, &share_led);
	if (ret) {
		goto err_share;
	}

	return 0;

err_share:
	led_classdev_unregister(&decline_led);
err_decline:
	led_classdev_unregister(&answer_led);
	return ret;
}

static void __exit hp_collab_leds_exit(void)
{
	hp_wmi_set_collab_led( (LED_MASK_ANSWER | LED_MASK_DECLINE | LED_MASK_SHARE), 0);
	led_classdev_unregister(&share_led);
	led_classdev_unregister(&decline_led);
	led_classdev_unregister(&answer_led);
}

module_init(hp_collab_leds_init);
module_exit(hp_collab_leds_exit);
MODULE_LICENSE("Dual BSD/GPL");
MODULE_DESCRIPTION("HP EliteBook Collaboration Keyboard LEDs");

