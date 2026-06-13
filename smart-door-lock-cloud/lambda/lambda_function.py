import json
import boto3
from datetime import datetime, timedelta
import uuid
import time

dynamodb = boto3.resource('dynamodb', region_name="us-east-1")
users = dynamodb.Table('Users')
logs = dynamodb.Table('rfid_logs')

last_intrusion = {}
remote_command = {}
intrusion_lock_until = 0

def waktu_wib():
    return (datetime.utcnow() + timedelta(hours=7)).strftime("%Y-%m-%d %H:%M:%S")

def save_log(uid, status):
    user = users.get_item(Key={'uid': uid}).get("Item")

    name = "UNKNOWN"
    if user:
        name = user.get("name", "UNKNOWN")

    logs.put_item(Item={
        "id": str(uuid.uuid4()),
        "uid": uid,
        "name": name,
        "status": status,
        "time": waktu_wib()
    })

def lambda_handler(event, context):
    global last_intrusion, remote_command, intrusion_lock_until

    try:
        # ===== EMAIL ACTION =====
        params = event.get("queryStringParameters")
        if params:
            action = params.get("action")
            uid = params.get("uid")

            if action == "allow":
                intrusion_lock_until = 0
                remote_command = {"action":"ALLOW","uid":uid}
                return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"ALLOW OK"}

            if action == "block":
                intrusion_lock_until = 0

                users.update_item(
                    Key={'uid':uid},
                    UpdateExpression="SET #s=:b",
                    ExpressionAttributeNames={'#s':'status'},
                    ExpressionAttributeValues={':b':'blocked'}
                )

                remote_command = {"action":"BLOCK","uid":uid}
                save_log(uid,"DIBLOKIR")

                return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"BLOCK OK"}

        body = json.loads(event["body"]) if event.get("body") else event

        # =============================
        # 🌐 GET LOGS (PRIORITAS)
        # =============================
        if body.get("get_logs") == True:
            res = logs.scan()
            items = res.get("Items", [])
            items = sorted(items, key=lambda x: x["time"], reverse=True)

            return {
                'statusCode':200,
                'headers':{'Access-Control-Allow-Origin':'*'},
                'body': json.dumps(items[:50])
            }

        # ===== CAMERA =====
        if body.get("check") == "camera":
            if last_intrusion.get("trigger_camera"):
                temp = last_intrusion
                last_intrusion = {}

                return {
                    'statusCode':200,
                    'headers':{'Access-Control-Allow-Origin':'*'},
                    'body': json.dumps(temp)
                }

            return {
                'statusCode':200,
                'headers':{'Access-Control-Allow-Origin':'*'},
                'body': json.dumps({"trigger_camera": False})
            }

        # ===== COMMAND EMAIL =====
        if body.get("check_command"):
            if remote_command:
                temp = remote_command
                remote_command = {}
                return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':json.dumps(temp)}

            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':json.dumps({"action":"NONE"})}

        # ===== GLOBAL LOCK (TIDAK GANGGU WEB) =====
        if time.time() < intrusion_lock_until:
            return {
                'statusCode':200,
                'headers':{'Access-Control-Allow-Origin':'*'},
                'body':"SYSTEM_LOCK"
            }

        # ===== LOG OFFLINE =====
        if body.get("log"):
            save_log(body.get("uid"), body.get("status"))
            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"LOG_OK"}

        uid = body.get("uid")
        pin = body.get("pin","")

        if not uid:
            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"ERROR"}

        user = users.get_item(Key={'uid':uid}).get("Item")

        # ❌ UID TIDAK ADA
        if not user:
            save_log(uid,"DITOLAK")

            last_intrusion = {
                "trigger_camera": True,
                "uid": uid,
                "name": "UNKNOWN"
            }

            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"DITOLAK"}

        # ❌ USER DIBLOK
        if user.get("status") == "blocked":
            save_log(uid,"DIBLOKIR")
            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"DITOLAK"}

        # ===== TUTUP =====
        if pin == "TUTUP":
            save_log(uid,"TUTUP")
            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"OK"}

        if pin == "":
            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"UID_VALID"}

        fail = int(user.get("fail_count",0))

        # ✅ PIN BENAR
        if pin == user["pin"]:
            users.update_item(
                Key={'uid':uid},
                UpdateExpression="SET fail_count=:z",
                ExpressionAttributeValues={':z':0}
            )
            save_log(uid,"BUKA")
            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"AKSES_DITERIMA"}

        # ❌ PIN SALAH
        fail += 1

        users.update_item(
            Key={'uid':uid},
            UpdateExpression="SET fail_count=:v",
            ExpressionAttributeValues={':v':fail}
        )

        save_log(uid,f"SALAH_{fail}")

        if fail == 4:
            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"LOCK30"}

        if fail == 5:
            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"LOCK60"}

        # 🚨 INTRUSION
        if fail >= 6:
            intrusion_lock_until = time.time() + 300

            users.update_item(
                Key={'uid':uid},
                UpdateExpression="SET fail_count=:z",
                ExpressionAttributeValues={':z':0}
            )

            save_log(uid,"INTRUSION")

            last_intrusion = {
                "trigger_camera": True,
                "uid": uid,
                "name": user.get("name","UNKNOWN")
            }

            return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"INTRUSION"}

        return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"PIN_SALAH"}

    except Exception as e:
        print(e)
        return {'statusCode':200,'headers':{'Access-Control-Allow-Origin':'*'},'body':"ERROR"}