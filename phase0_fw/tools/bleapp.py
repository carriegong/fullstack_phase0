import asyncio
from bleak import BleakScanner

async def main():
    devices = await BleakScanner.discover(timeout=10)

    for device in devices:
        if device.name == "LED_Flower":
            print("Found!")
            print(device)

asyncio.run(main())