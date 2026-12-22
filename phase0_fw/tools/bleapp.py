import asyncio
from bleak import BleakScanner, BleakClient

DEVICE_NAME = "LED_Flower"

SERVICE_UUID = "7b6a0001-8e7d-4c2a-9f31-6d5a0b2c1000"
BATTERY_UUID = "7b6a0002-8e7d-4c2a-9f31-6d5a0b2c1000"


def decode_battery(data):
    voltage_mv = int.from_bytes(data[0:2], byteorder="little")
    percentage = data[2]
    charging = data[3]

    print(
        f"Battery: {voltage_mv} mV | "
        f"{percentage}% | "
        f"Charging: {'Yes' if charging else 'No'}"
    )


def battery_notification(sender, data):
    print("Notification received:")
    decode_battery(data)


async def main():

    print("Scanning for LED_Flower...")

    device = await BleakScanner.find_device_by_name(
        DEVICE_NAME,
        timeout=10
    )

    if device is None:
        print("LED_Flower not found!")
        return

    print(f"Found: {device.address}")

    async with BleakClient(device) as client:

        print("Connected:", client.is_connected)

        print("\nDiscovering services...")

        for service in client.services:
            print("Service:", service.uuid)

        print("\nReading battery...")

        data = await client.read_gatt_char(BATTERY_UUID)
        decode_battery(data)

        print("\nSubscribing to battery notifications...")

        await client.start_notify(
            BATTERY_UUID,
            battery_notification
        )

        print("Listening for battery updates. Press Ctrl+C to stop.")

        while True:
            await asyncio.sleep(1)


asyncio.run(main())