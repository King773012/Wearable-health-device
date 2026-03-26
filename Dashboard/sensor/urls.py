from django.contrib import admin
from django.urls import path, include
from . import views 
urlpatterns = [
    path('', views.login_page, name = 'login' ),
    path('register/', views.register, name = 'register' ),
    path('logout/', views.logout_page, name = 'logout' ),
    path('home/', views.home, name = 'home'),
    path('base/', views.base, name = 'base' ),
    path('notification/',views.notification, name='notification'),
    path("chart/temp/", views.chart_temp, name="chart_temp"),
    path("chart/heart/", views.chart_heart, name="chart_heart"),
    path("chart/spo2/", views.chart_spo2, name="chart_spo2"),
    path('api/push/', views.api_push_sensor),
    path('api/fall/', views.api_push_fall),
    path('api/latest/', views.api_latest_data),
]
