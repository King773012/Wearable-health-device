# from django.db import models
# from django.contrib.auth.models import User
# from django.contrib.auth.forms import UserCreationForm


# class CreateUserForm(UserCreationForm):
#     class Meta:
#         model = User
#         fields = ['username', 'email', 'first_name', 'last_name', 'password1', 'password2']


# class SensorData(models.Model):
#     heart_rate = models.IntegerField(null=True, blank=True)
#     temperature = models.FloatField(null=True, blank=True)
#     spo2 = models.IntegerField(null=True, blank=True)
#     fall_detected = models.BooleanField(default=False)

#     timestamp = models.DateTimeField(auto_now_add=True)

#     def __str__(self):
#         return f"[{self.timestamp}] HR={self.heart_rate}, Temp={self.temperature}, SpO2={self.spo2}"


# class FallEvent(models.Model):
#     timestamp = models.DateTimeField(auto_now_add=True)
#     severity = models.CharField(max_length=20, default="normal")  # minor / hard
#     message = models.CharField(max_length=255, default="Fall detected")

#     def __str__(self):
#         return f"{self.message} (severity={self.severity}) at {self.timestamp}"


# class Notification(models.Model):
#     timestamp = models.DateTimeField(auto_now_add=True)
#     message = models.CharField(max_length=255)
#     read = models.BooleanField(default=False)

#     def __str__(self):
#         return f"[{self.timestamp}] {self.message}"


from django.db import models
from django.contrib.auth.models import User
from django.contrib.auth.forms import UserCreationForm


# ================= USER =================
class CreateUserForm(UserCreationForm):
    class Meta:
        model = User
        fields = [
            'username',
            'email',
            'first_name',
            'last_name',
            'password1',
            'password2'
        ]


# ================= SENSOR DATA =================
class SensorData(models.Model):
    heart_rate = models.IntegerField(null=True, blank=True)
    temperature = models.FloatField(null=True, blank=True)
    spo2 = models.IntegerField(null=True, blank=True)

    timestamp = models.DateTimeField(auto_now_add=True)

    def __str__(self):
        return f"[{self.timestamp}] HR={self.heart_rate}, Temp={self.temperature}, SpO2={self.spo2}"


# ================= FALL EVENT =================
class FallEvent(models.Model):
    timestamp = models.DateTimeField(auto_now_add=True)
    severity = models.CharField(max_length=20, default="normal")  # normal / hard
    message = models.CharField(max_length=255, default="Fall detected")

    def __str__(self):
        return f"{self.message} ({self.severity}) @ {self.timestamp}"


# ================= NOTIFICATION =================
class Notification(models.Model):

    LEVEL_CHOICES = (
        ("info", "Info"),
        ("warning", "Warning"),
        ("critical", "Critical"),
    )

    timestamp = models.DateTimeField(auto_now_add=True)
    message = models.CharField(max_length=255)
    level = models.CharField(
        max_length=10,
        choices=LEVEL_CHOICES,
        default="warning"
    )
    read = models.BooleanField(default=False)

    def __str__(self):
        return f"[{self.level.upper()}] {self.message}"
