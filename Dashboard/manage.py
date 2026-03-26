#!/usr/bin/env python
"""Django's command-line utility for administrative tasks."""
import os
import sys


def main():
    """Run administrative tasks."""
    os.environ.setdefault('DJANGO_SETTINGS_MODULE', 'dashboard.settings')
    try:
        from django.core.management import execute_from_command_line
    except ImportError as exc:
        raise ImportError(
            "Couldn't import Django. Are you sure it's installed and "
            "available on your PYTHONPATH environment variable? Did you "
            "forget to activate a virtual environment?"
        ) from exc
    execute_from_command_line(sys.argv)


if __name__ == '__main__':
    main()


# D:\PYTHON\python.exe manage.py runserver 0.0.0.0:8000
# pip install django-allauth
# mosquitto.exe -p 1884

# run SQL=XAMPP

# cd "C:\Program Files\mosquitto"
# mosquitto.exe -c mosquitto.conf -v

# D:\PYTHON\python.exe manage.py runserver

# D:\PYTHON\python.exe sensor\mqtt_listener.py





## netstat -ano | findstr 1884


## config mosquito auto run when startup
    # sc config mosquitto start= auto
    # net start mosquitto
    # sc query mosquitto
##
## disable mosquito auto startup
    # net stop mosquitto
    # sc config mosquitto start= disabled
    # sc query mosquitto
##


