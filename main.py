import sensor, image, time, ml, gc, uos, sys, math
from pyb import Servo, LED, UART

print("[BOOT] Free mem:", gc.mem_free())

# === UART 与 STM32 通信 (二进制帧协议) ===
FRAME_HEAD1 = 0xAA
FRAME_HEAD2 = 0xBB
FRAME_TAIL  = 0x55
CMD_START        = 0x01
CMD_STOP         = 0x00
CMD_FATIGUE      = 0x02
CMD_TRACK        = 0x03
CMD_POSTURE      = 0x04

# 结果回传 (OpenMV → STM32)
RES_FATIGUE      = 0x10
RES_POSTURE      = 0x11

def send_result(res_type, res_val):
    """发送结果帧给 STM32: AA BB 02 [type] [val] SUM 55"""
    b0, b1, length = FRAME_HEAD1, FRAME_HEAD2, 0x02
    cs = (b0 + b1 + length + res_type + res_val) & 0xFF
    uart.write(bytes([b0, b1, length, res_type, res_val, cs, FRAME_TAIL]))

uart = UART(1, 115200)
uart.init(115200, bits=8, parity=None, stop=1)

rx_state = 0
rx_len = 0
rx_cnt = 0
rx_sum = 0
rx_buf = bytearray(256)

def parse_cmd():
    global rx_state, rx_len, rx_cnt, rx_sum
    while uart.any():
        byte = uart.readchar() & 0xFF
        if rx_state == 0:
            if byte == FRAME_HEAD1:
                rx_state = 1
                rx_sum = FRAME_HEAD1
        elif rx_state == 1:
            if byte == FRAME_HEAD2:
                rx_state = 2
                rx_sum += FRAME_HEAD2
            else:
                rx_state = 0
        elif rx_state == 2:
            rx_len = byte
            rx_cnt = 0
            rx_sum += byte
            rx_state = 3 if rx_len > 0 else 4
        elif rx_state == 3:
            rx_buf[rx_cnt] = byte
            rx_cnt += 1
            rx_sum += byte
            if rx_cnt >= rx_len:
                rx_state = 4
        elif rx_state == 4:
            if byte == (rx_sum & 0xFF):
                rx_state = 5
            else:
                rx_state = 0
        elif rx_state == 5:
            rx_state = 0
            if byte == FRAME_TAIL and rx_len > 0:
                return rx_buf[0]
    return None

# === 加载模型 ===
gc.collect()
face_net = None       # 人脸跟踪 + 疲劳检测共用
posture_net = None    # 坐姿识别专用
face_labels = ["background", "awake", "yawn"]
posture_labels = ["background", "good", "hunch"]

# 人脸/疲劳模型: trained.tflite + labels.txt (和 main(8).py 一致)
try:
    face_net = ml.Model("trained.tflite",
        load_to_fb=uos.stat('trained.tflite')[6] > (gc.mem_free() - (64*1024)))
    try:
        face_labels = [line.rstrip('\n') for line in open("labels.txt")]
    except: pass
    print("[BOOT] Face/Fatigue Model OK, labels:", face_labels)
except Exception as e:
    print("[BOOT] Face/Fatigue Model FAIL:", e)

gc.collect()
# 坐姿模型: posture_model.tflite + posture_labels.txt
try:
    posture_net = ml.Model("posture_model.tflite",
        load_to_fb=uos.stat('posture_model.tflite')[6] > (gc.mem_free() - (64*1024)))
    try:
        posture_labels = [line.rstrip('\n') for line in open("posture_labels.txt")]
    except: pass
    print("[BOOT] Posture Model OK, labels:", posture_labels)
except Exception as e:
    print("[BOOT] Posture Model FAIL:", e)

# === 摄像头 ===
sensor.reset()
sensor.set_pixformat(sensor.RGB565)
sensor.set_framesize(sensor.QVGA)
sensor.set_windowing((240, 240))
sensor.skip_frames(time=2000)
print("[BOOT] Camera OK")

# === 人脸检测（FOMO 模型 trained.tflite）===
MIN_CONFIDENCE = 0.3    # FOMO 检测最小置信度 (和 test_fatigue.py 一致)
FOMO_MIN_CONF = 0.3     # 人脸检测最小置信度
face_x = 120
face_y = 120
face_w = 0
face_h = 0
face_conf = 0

# 丢失追踪参数
TRACK_MAX_LOST = 15    # 最多预测追踪帧数
track_lost_cnt = 0
vx = 0  # 速度估计
vy = 0
last_scan_time = 0

# === 疲劳检测参数（和 test_fatigue.py 1:1 对应）===
fatigue_labels = ["background", "awake", "yawn"]
state_history = []         # 滑动窗口
HISTORY_SIZE = 10          # 滑动窗口大小 (加大减少误判)
YAWN_RATIO = 0.6           # yawn 占比阈值

# === 坐姿识别参数（FOMO 模型直接检测 good/hunch）===
posture_labels = ["background", "good", "hunch"]
min_confidence = 0.3
threshold_list = [(math.ceil(min_confidence * 255), 255)]

posture_history = []      # 滑动窗口滤波
HISTORY_SIZE = 5          # 连续 N 帧投票决定最终姿态
POSTURE_HUNCH_RATIO = 0.6 # hunch 占比超过此值则判定驼背

def fomo_post_process(model, inputs, outputs):
    ob, oh, ow, oc = model.output_shape[0]
    x_scale = inputs[0].roi[2] / ow
    y_scale = inputs[0].roi[3] / oh
    scale = min(x_scale, y_scale)
    x_offset = ((inputs[0].roi[2] - (ow * scale)) / 2) + inputs[0].roi[0]
    y_offset = ((inputs[0].roi[3] - (ow * scale)) / 2) + inputs[0].roi[1]
    l = [[] for i in range(oc)]
    for i in range(oc):
        img = image.Image(outputs[0][0, :, :, i] * 255)
        blobs = img.find_blobs(threshold_list, x_stride=1, y_stride=1, area_threshold=1, pixels_threshold=1)
        for b in blobs:
            rect = b.rect()
            x, y, w, h = rect
            score = img.get_statistics(thresholds=threshold_list, roi=rect).l_mean() / 255.0
            x = int((x * scale) + x_offset)
            y = int((y * scale) + y_offset)
            w = int(w * scale)
            h = int(h * scale)
            l[i].append((x, y, w, h, score))
    return l

# === PID 控制器 ===
class PID:
    def __init__(self, p, i=0, d=0):
        self.kp = p
        self.ki = i
        self.kd = d
        self.e = 0
        self.sum = 0
        self.t = time.ticks_ms()
        self.max_sum = 100

    def run(self, err):
        now = time.ticks_ms()
        dt = time.ticks_diff(now, self.t) / 1000.0
        self.t = now
        if dt <= 0 or dt > 0.5:
            dt = 0.03
        out = self.kp * err
        if self.ki:
            self.sum += err * dt
            self.sum = max(-self.max_sum, min(self.max_sum, self.sum))
            out += self.ki * self.sum
        if self.kd:
            out += self.kd * (err - self.e) / dt
        self.e = err
        return out

pan_pid = PID(p=0.02, i=0.001, d=0.01)
tilt_pid = PID(p=0.025, i=0.001, d=0.01)
MAX_STEP = 3  # 每帧最大转动角度

# === 舵机 ===
pan = Servo(1)
tilt = Servo(2)
pan.angle(0)
tilt.angle(30)
time.sleep_ms(500)

# === LED ===
led = LED(1)

# === 模式（互斥，只能同时工作其中一个）===
MODE_TRACK   = 0  # 人脸跟踪（舵机PID追踪）
MODE_FATIGUE = 1  # 疲劳检测
MODE_POSTURE = 2  # 坐姿识别
mode = MODE_TRACK

# === 定时状态上报（每 2 分钟向 STM32 发送一次状态）===
STATUS_REPORT_MS = 120000  # 2 分钟
last_report_time = 0

def send_status_report():
    """向 STM32 发送当前状态帧"""
    if mode == MODE_TRACK:
        state = 0x01  # 跟踪中
    elif mode == MODE_FATIGUE:
        state = 0x02  # 疲劳检测中
    else:
        state = 0x03  # 坐姿识别中
    # 帧格式: AA BB 03 <state> <face_x_l> <face_x_h> <sum> 55
    buf = bytearray(8)
    buf[0] = FRAME_HEAD1   # 0xAA
    buf[1] = FRAME_HEAD2   # 0xBB
    buf[2] = 0x03          # 数据长度
    buf[3] = state
    buf[4] = last_fx & 0xFF
    buf[5] = (last_fx >> 8) & 0xFF
    buf[6] = (buf[2] + buf[3] + buf[4] + buf[5]) & 0xFF  # checksum
    buf[7] = FRAME_TAIL    # 0x55
    try:
        uart.write(buf)
    except:
        pass

# === 状态 ===
locked = False
lost = 0
running = True      # 上电自动开始跟踪
last_fx = 120
last_fy = 120
last_fh = 60

gc.collect()
print("[BOOT] Ready, free:", gc.mem_free())
clock = time.clock()

# 辅助：用 FOMO 模型检测人脸
def detect_faces_fomo(img):
    if face_net is None:
        return [], 0
    results = []
    try:
        for i, det in enumerate(face_net.predict([img], callback=fomo_post_process)):
            if i == 0: continue   # 跳过 background 类
            if len(det) == 0: continue
            for x, y, w, h, score in det:
                if score > FOMO_MIN_CONF:
                    results.append((x, y, w, h, score))
    except Exception as e:
        print("[FOMO] err:", e)
    if len(results) == 0:
        print("[FOMO] no dets")
    return results, len(results)

while True:
    try:
        clock.tick()

        cmd = parse_cmd()
        if cmd == CMD_START:
            sensor.sleep(False)      # 唤醒摄像头
            running = True
            locked = False
            track_lost_cnt = 0
            pan_pid.sum = 0
            tilt_pid.sum = 0
            state_history.clear()
            posture_history.clear()
            print("CMD: START (mode=%d)" % mode)
        elif cmd == CMD_STOP:
            running = False
            led.off()
            pan.angle(0)
            tilt.angle(30)
            sensor.sleep(True)       # 摄像头休眠, 降低功耗
            print("CMD: STOP (sensor sleep)")
        elif cmd == CMD_TRACK:
            sensor.sleep(False)      # 唤醒摄像头
            running = True
            mode = MODE_TRACK
            locked = False
            pan_pid.sum = 0
            tilt_pid.sum = 0
            state_history.clear()
            led.off()
            print("CMD: TRACK MODE")
        elif cmd == CMD_FATIGUE:
            sensor.sleep(False)      # 唤醒摄像头
            running = True
            mode = MODE_FATIGUE
            state_history.clear()
            pan.angle(0)
            tilt.angle(30)
            led.off()
            print("CMD: FATIGUE MODE")
        elif cmd == CMD_POSTURE:
            sensor.sleep(False)      # 唤醒摄像头
            running = True
            mode = MODE_POSTURE
            posture_history.clear()
            pan.angle(0)
            tilt.angle(30)
            led.off()
            print("CMD: POSTURE MODE")

        if not running:
            led.on()
            time.sleep_ms(50)
            led.off()
            time.sleep_ms(50)
            gc.collect()
            continue

        # === 正常工作 ===
        img = sensor.snapshot()
        fps = clock.fps()

        # ═══════════════════════════════════════════════
        # 模式1: 人脸跟踪 (和 main(8).py 一致)
        # ═══════════════════════════════════════════════
        if mode == MODE_TRACK:
            has_face = False
            if face_net is not None:
                fomo_dets, _ = detect_faces_fomo(img)
                if fomo_dets:
                    best = max(fomo_dets, key=lambda r: r[4])
                    x, y, w, h, score = best
                    face_x = x + w // 2
                    face_y = y + h // 2
                    face_w = w
                    face_h = h
                    face_conf = score
                    has_face = True

            if has_face:
                track_lost_cnt = 0
                fx = face_x
                fy = face_y
                fh = face_h
                vx = vx * 0.5 + (fx - last_fx) * 0.5
                vy = vy * 0.5 + (fy - last_fy) * 0.5
                last_fx = int(last_fx * 0.75 + fx * 0.25)
                last_fy = int(last_fy * 0.75 + fy * 0.25)
                last_fh = int(last_fh * 0.75 + fh * 0.25)

                dx = last_fx - 120
                dy = last_fy - 120
                if locked and (abs(dx) > 20 or abs(dy) > 20):
                    locked = False
                if not locked:
                    if abs(dx) > 4:
                        step = pan_pid.run(-dx)
                        step = max(-MAX_STEP, min(MAX_STEP, step))
                        new_angle = pan.angle() + step
                        pan.angle(max(-90, min(90, new_angle)))
                    if abs(dy) > 4:
                        step = tilt_pid.run(-dy)
                        step = max(-MAX_STEP, min(MAX_STEP, step))
                        new_angle = tilt.angle() + step
                        tilt.angle(max(-35, min(55, new_angle)))
                    if abs(dx) <= 4 and abs(dy) <= 4:
                        locked = True
                        pan_pid.sum = 0
                        tilt_pid.sum = 0
            else:
                track_lost_cnt += 1
                if track_lost_cnt <= TRACK_MAX_LOST and last_fh > 0:
                    last_fx = int(last_fx + vx * 0.7)
                    last_fy = int(last_fy + vy * 0.7)
                    last_fx = max(20, min(220, last_fx))
                    last_fy = max(20, min(220, last_fy))
                    vx *= 0.8
                    vy *= 0.8
                elif track_lost_cnt > TRACK_MAX_LOST * 2:
                    locked = False
                    now = time.ticks_ms()
                    if time.ticks_diff(now, last_scan_time) > 200:
                        lost += 1
                        a = pan.angle()
                        if a >= 15: pan.angle(-15)
                        elif a <= -15: pan.angle(15)
                        else: pan.angle(a + 5)
                        last_scan_time = now

            img.draw_string(5, 5, "TRACK %dfps" % fps, color=(255,255,255))
            send_result(0x10, 0x00)  # 空状态回传

        # ═══════════════════════════════════════════════
        # 模式2: 疲劳检测 (test_fatigue.py 原版 + 三状态判定)
        # ═══════════════════════════════════════════════
        elif mode == MODE_FATIGUE:
            detections = face_net.predict([img], callback=fomo_post_process)

            # 找最高置信度的非背景检测
            best_label = "none"
            best_score = 0

            for i, dlist in enumerate(detections):
                if i == 0: continue
                if not dlist: continue
                for x, y, w, h, score in dlist:
                    if score > MIN_CONFIDENCE and score > best_score:
                        best_score = score
                        best_label = fatigue_labels[i]

            # 滑动窗口投票
            state_history.append(best_label)
            if len(state_history) > HISTORY_SIZE:
                state_history.pop(0)

            # 三状态判定 (和 test_fatigue.py 的 YAWN_RATIO 逻辑一致)
            n = len(state_history)
            if n >= 3:
                yawn_cnt = state_history.count("yawn")
                awake_cnt = state_history.count("awake")
                yawn_ratio = yawn_cnt / n

                if yawn_ratio >= 0.5:
                    # yawn ≥50% → 睡眠
                    fatigue_state = "sleep"
                elif yawn_ratio >= 0.3:
                    # yawn 30%~50% → 疲劳
                    fatigue_state = "fatigue"
                elif awake_cnt >= n * 0.6:
                    # awake ≥60% → 清醒
                    fatigue_state = "awake"
                else:
                    fatigue_state = best_label
            else:
                fatigue_state = best_label

            # 显示
            if fatigue_state == "fatigue":
                status_color = (255, 0, 0)
                led.on()
            elif fatigue_state == "sleep":
                status_color = (255, 165, 0)
                led.on()
            elif fatigue_state == "awake":
                status_color = (0, 255, 0)
                led.off()
            else:
                status_color = (255, 255, 255)
                led.off()

            img.draw_string(5, 5, fatigue_state, color=status_color, scale=2)
            img.draw_string(5, 220, "%.1f FPS" % fps, color=(255,255,255))

            # 状态回传: 0x00=清醒, 0x01=疲劳, 0x02=睡眠
            if fatigue_state == "fatigue":
                send_result(RES_FATIGUE, 0x01)
            elif fatigue_state == "sleep":
                send_result(RES_FATIGUE, 0x02)
            else:
                send_result(RES_FATIGUE, 0x00)

        # ═══════════════════════════════════════════════
        # 模式3: 坐姿识别 (test_posture.py 原版逻辑)
        # ═══════════════════════════════════════════════
        elif mode == MODE_POSTURE:
            detections = posture_net.predict([img], callback=fomo_post_process)

            posture = "none"
            best_score = 0

            # 调试：打印各类别检测数
            debug_parts = []
            for i, dlist in enumerate(detections):
                count = len(dlist)
                if count > 0:
                    debug_parts.append("%s:%d" % (posture_labels[i], count))
                if i == 0:
                    continue  # 跳过 background
                if not dlist:
                    continue

                for x, y, w, h, score in dlist:
                    if score > best_score:
                        best_score = score
                        posture = posture_labels[i]

                    cx = math.floor(x + w / 2)
                    cy = math.floor(y + h / 2)
                    img.draw_circle((cx, cy, 12), color=(0, 255, 0) if posture_labels[i] == "good" else (255, 0, 0), thickness=2)
                    img.draw_string(x + 3, y - 12, "%s %.2f" % (posture_labels[i], score),
                                    color=(0, 255, 0) if posture_labels[i] == "good" else (255, 0, 0))

            # 状态显示
            if posture == "good":
                status = "Good Posture"
                status_color = (0, 255, 0)
                led.off()
            elif posture == "hunch":
                status = "HUNCH! Sit up!"
                status_color = (255, 0, 0)
                led.on()
            else:
                status = "No person"
                status_color = (255, 255, 255)

            img.draw_string(5, 5, status, color=status_color, scale=2)
            img.draw_string(5, 220, "%.1f FPS" % fps, color=(255,255,255))

            # 状态回传
            if posture == "hunch":
                send_result(RES_POSTURE, 0x01)
            else:
                send_result(RES_POSTURE, 0x00)

        # 所有模式零等待 — 帧率由传感器 + 推理时间自然决定

    except Exception as e:
        print("[LOOP] ERROR:", e)
        sys.print_exception(e)
        time.sleep_ms(1000)
