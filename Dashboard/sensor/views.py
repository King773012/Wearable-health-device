from django.shortcuts import render, redirect
from django.contrib.auth import authenticate, login, logout
from django.contrib import messages
from django.http import JsonResponse
from django.views.decorators.csrf import csrf_exempt
from django.utils import timezone
from datetime import timedelta
import json

from .models import (
    CreateUserForm,
    SensorData,
    FallEvent,
    Notification
)
print(timezone.now())
# ================= ALERT THRESHOLDS =================
TEMP_HIGH = 38.0
HEART_LOW = 50
HEART_HIGH = 120
SPO2_LOW = 92

ALERT_COOLDOWN = 30  # seconds

def home(request):
    return render(request, 'home.html')


def base(request):
    return render(request, 'base.html')

def notification(request):
    notifications = Notification.objects.order_by('-timestamp')
    return render(request, 'notification.html', {'notifications': notifications})


def register(request):
    form = CreateUserForm(request.POST or None)
    if request.method == 'POST' and form.is_valid():
        form.save()
        return redirect('login')
    return render(request, 'register.html', {"form": form})


def login_page(request):
    if request.user.is_authenticated:
        return redirect('home')

    if request.method == 'POST':
        user = authenticate(
            request,
            username=request.POST.get('username'),
            password=request.POST.get('password')
        )
        if user:
            login(request, user)
            return redirect('home')
        messages.error(request, "Wrong username or password")

    return render(request, 'login.html')


def logout_page(request):
    logout(request)
    return redirect('login')


# ================= HELPER: CREATE NOTIFICATION =================
def create_notification(message, level="warning"):
    time_limit = timezone.now() - timedelta(seconds=ALERT_COOLDOWN)

    exists = Notification.objects.filter(
        message=message,
        timestamp__gte=time_limit
    ).exists()

    if not exists:
        Notification.objects.create(
            message=message,
            level=level
        )


# ================= API: PUSH SENSOR =================
@csrf_exempt
def api_push_sensor(request):
    if request.method != "POST":
        return JsonResponse({"error": "POST only"}, status=400)

    try:
        data = json.loads(request.body.decode())

        hr = data.get("heart_rate")
        temp = data.get("temperature")
        spo2 = data.get("spo2")

        sensor = SensorData.objects.create(
            heart_rate=hr,
            temperature=temp,
            spo2=spo2
        )

        # ===== CHECK ALERTS =====
        if temp is not None and temp >= TEMP_HIGH:
            create_notification(
                f"High temperature: {temp} °C",
                level="critical"
            )

        if hr is not None and (hr <= HEART_LOW or hr >= HEART_HIGH):
            create_notification(
                f"Abnormal heart rate: {hr} BPM",
                level="critical"
            )

        if spo2 is not None and spo2 <= SPO2_LOW:
            create_notification(
                f"Low SpO₂: {spo2} %",
                level="critical"
            )

        return JsonResponse({"status": "ok"})

    except Exception as e:
        return JsonResponse({"error": str(e)}, status=500)


# ================= API: PUSH FALL =================
@csrf_exempt
def api_push_fall(request):
    if request.method != "POST":
        return JsonResponse({"error": "POST only"}, status=400)

    data = json.loads(request.body.decode())
    severity = data.get("severity", "normal")

    FallEvent.objects.create(
        severity=severity,
        message="Fall detected"
    )

    create_notification(
        "Fall detected",
        level="critical"
    )

    return JsonResponse({"status": "fall saved"})


# ================= API: LATEST DATA (READ ONLY) =================
def api_latest_data(request):
    last = SensorData.objects.order_by('-timestamp').first()

    if not last:
        return JsonResponse({"error": "no data"}, status=404)

    now = timezone.now()
    fall_recent = FallEvent.objects.filter(
        timestamp__gte=now - timedelta(seconds=30)
    ).exists()

    notifications = Notification.objects.filter(
        read=False
    ).order_by('-timestamp')[:10]

    return JsonResponse({
        "heart_rate": last.heart_rate,
        "temperature": last.temperature,
        "spo2": last.spo2,
        "fall_detected": fall_recent,
        "notifications": [
            {
                "message": n.message,
                "level": n.level,
                "timestamp": timezone.localtime(n.timestamp).strftime("%H:%M:%S")
            } for n in notifications
        ]
    })
# ================= CHART PAGES =================
def chart_temp(request):
    data = SensorData.objects.order_by('-timestamp')[:100][::-1]
    return render(request, "charts/chart_temp.html", {
        "labels": [ timezone.localtime(d.timestamp).strftime("%H:%M:%S")
             for d in data],
        "data": [d.temperature for d in data],
        "title": "Temperature (°C)"
    })


def chart_heart(request):
    data = SensorData.objects.order_by('-timestamp')[:100][::-1]
    return render(request, "charts/chart_heart.html", {
        "labels": [ timezone.localtime(d.timestamp).strftime("%H:%M:%S")
             for d in data],
        "data": [d.heart_rate for d in data],
        "title": "Heart Rate (BPM)"
    })


def chart_spo2(request):
    data = SensorData.objects.order_by('-timestamp')[:100][::-1]
    return render(request, "charts/chart_spo2.html", {
        "labels": [ timezone.localtime(d.timestamp).strftime("%H:%M:%S")
             for d in data],
        "data": [d.spo2 for d in data],
        "title": "SpO₂ (%)"
    })
