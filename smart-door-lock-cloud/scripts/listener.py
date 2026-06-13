import requests
import time
from camera import capture_intrusion

API_URL = "URL_lambda"

print("📡 Listener jalan...")

while True:
    try:
        res = requests.post(
            API_URL,
            json={"check": "camera"},
            timeout=10
        )

        text = res.text.strip()

        # 🔥 DEBUG BIAR KELIATAN
        print("RAW:", text)

        # ===== CEK JSON VALID =====
        if text.startswith("{"):
            data = res.json()

            if data.get("trigger_camera"):
                uid = data.get("uid", "UNKNOWN")
                name = data.get("name", "UNKNOWN")

                print(f"🚨 INTRUSION: {name} ({uid})")
                capture_intrusion(uid, name)

        else:
            # 🔥 ini normal (bukan error lagi)
            print("Skip (bukan JSON)")

    except requests.exceptions.Timeout:
        print("⏳ Timeout")

    except Exception as e:
        print("❌ Error:", e)

    time.sleep(2)