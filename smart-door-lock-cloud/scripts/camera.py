import cv2
import smtplib
from datetime import datetime

EMAIL_ADDRESS = "email_user"
EMAIL_PASSWORD = "app_password_email_user"

API_URL = "URL_lambda"

def capture_intrusion(uid, name):
    cam = cv2.VideoCapture(0)
    ret, frame = cam.read()

    if ret:
        timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
        filename = f"intrusion_{name}_{uid}_{timestamp}.jpg"

        cv2.imwrite(filename, frame)
        print("📸 Foto:", filename)

        send_email_with_image(filename, name, uid)

    else:
        print("❌ Kamera gagal")

    cam.release()

def send_email_with_image(filename, name, uid):
    try:
        from email.mime.multipart import MIMEMultipart
        from email.mime.text import MIMEText
        from email.mime.image import MIMEImage
        import time

        msg = MIMEMultipart("related")
        msg['Subject'] = "🚨 INTRUSION + FOTO"
        msg['From'] = EMAIL_ADDRESS
        msg['To'] = EMAIL_ADDRESS

        msg_alt = MIMEMultipart("alternative")

        name = str(name).strip().upper()

        if name == "UNKNOWN":
            html = f"""
            <h2>⚠️ AKSES TIDAK DIKENAL</h2>
            <p>UID: {uid}</p>
            """
        else:
            ts = int(time.time())

            html = f"""
            <h2>🚨 INTRUSION DETECTED</h2>
            <p>Nama: {name}</p>
            <p>UID: {uid}</p>

            <p><a href="{API_URL}?action=allow&uid={uid}&ts={ts}">👉 TERIMA</a></p>
            <p><a href="{API_URL}?action=block&uid={uid}&ts={ts}">👉 TOLAK</a></p>
            """

        msg_alt.attach(MIMEText(html, "html"))
        msg.attach(msg_alt)

        with open(filename, 'rb') as f:
            img = MIMEImage(f.read(), name=filename)
            msg.attach(img)

        # 🔥 FIX SMTP (WAJIB)
        with smtplib.SMTP('smtp.gmail.com', 587) as smtp:
            smtp.starttls()
            smtp.login(EMAIL_ADDRESS, EMAIL_PASSWORD)
            smtp.send_message(msg)

        print("📧 Email terkirim")

    except Exception as e:
        print("❌ Email gagal:", e)