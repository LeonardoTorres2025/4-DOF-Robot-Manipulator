# -*- coding: utf-8 -*-
"""
Versión 3 de interfaz de usuario para el robot de Trabajo terminal
Alumnos: 
    -Torres Leyva Leonardo
    -Serrano Pérez Fátima Monserrat
    -Vazquez Olvera Lizeth
Título: Plataforma móvil omnidireccional con manipulador robótico de 4 GDL
para el acompañamiento de la unidad de aprendizaje de autómatas industriales.
"""

import tkinter as tk
from tkinter import ttk, font, messagebox
from PIL import Image, ImageTk
import datetime
import locale
import serial
import serial.tools.list_ports  # <--- Librería para escanear los puertos disponibles
import time

# Importa todas las clases, agregar bibliotecas.nombre_archivo import nombre_clase
from bibliotecas.Ventana_principal import Ventana_Principal
from bibliotecas.Brazo_Robotico import BrazoRobotico
from bibliotecas.Plataforma_movil import Plataformamovil
from bibliotecas.Control_brazo import control_b
from bibliotecas.CI_Plataforma import CI
from bibliotecas.CD_Plataforma import CD
from bibliotecas.Plataforma_P import Plataforma_P
from bibliotecas.Modo_Libre import control
from bibliotecas.Plataforma_1 import Plataforma_1
from bibliotecas.Plataforma_2 import Plataforma_2
from bibliotecas.Arm_Platform import Conjunto
from bibliotecas.Pos_safe import Segura
from bibliotecas.CinematicaDirecta import cin_dir
from bibliotecas.CinematicaInversa import cin_inv
from bibliotecas.CD_Resp_User import Resp_CD_usuario
from bibliotecas.CI_Resp_User import Resp_CI_usuario
from bibliotecas.CD_Resp import Resp_CD
from bibliotecas.CI_Resp import Resp_CI
from bibliotecas.TrayectoP import Trayectorias
from bibliotecas.AccionesConjuntas import Conj_Accion

SMALLFONT = ("Helvetica", 11, "bold") #Para la fecha y hora

#Contenedor principal
class tkinterApp(tk.Tk):
    def __init__(self, *args, **kwargs): 
        tk.Tk.__init__(self, *args, **kwargs)
        
        # Comunicación serial automática con la ESP32
        self.ser = self.conectar_puerto_automatico()
        
        container = tk.Frame(self)
        container.pack(side = "top", fill = "both", expand = True)    
        container.grid_rowconfigure(0, weight = 1)
        container.grid_columnconfigure(0, weight = 1)
        
        # Fecha y hora
        try:
            locale.setlocale(locale.LC_TIME, 'es_MX.UTF-8')
        except locale.Error:
            print("Advertencia: No se pudo establecer la localización a español.")        
            
        self.label_fecha_hora = ttk.Label(self, text="", font=SMALLFONT, background="#f4e2ff", foreground="black")
        self.label_fecha_hora.place(relx=0.005, rely=0.97)
        
        self.actualizar_fecha_hora()
        
        # IMPORTACIÓN DE VENTANAS     
        self.frames = {}  
        for F in (Ventana_Principal,BrazoRobotico,Plataforma_P,Plataforma_1,Conjunto,Segura,
                  cin_dir,cin_inv, Resp_CD_usuario, Resp_CD,Resp_CI_usuario, Resp_CI,
                  Trayectorias,control, Conj_Accion,CI,CD,Plataforma_2,control_b,Plataformamovil): 
            frame = F(container, self)
            self.frames[F] = frame 
            frame.grid(row = 0, column = 0, sticky ="nsew")
        self.show_frame(Ventana_Principal)
        
        #Liberar al puerto serial después de cerrar la ventana
        self.protocol("WM_DELETE_WINDOW", self.on_closing)

    def conectar_puerto_automatico(self):
        """Escanea los puertos COM disponibles y busca automáticamente el chip de la ESP32 (CP210x, CH340, etc.)"""
        puertos = list(serial.tools.list_ports.comports())
        puerto_encontrado = None

        for puerto in puertos:
            descripcion = puerto.description.upper()
            # Identificadores comunes en convertidores USB a Serial de ESP32 / Arduinos
            if any(key in descripcion for key in ["CP210", "CH340", "USB-SERIAL", "CH341", "FTDI", "ESP32"]):
                puerto_encontrado = puerto.device
                print(f"🔍 Dispositivo compatible detectado en: {puerto.device} ({puerto.description})")
                break

        # Si no encontró por descripción específica pero hay algún puerto conectado, toma el primero disponible como alternativa
        if not puerto_encontrado and len(puertos) > 0:
            puerto_encontrado = puertos[0].device
            print(f"⚠️ No se identificó el chip exacto, intentando con el primer puerto disponible: {puerto_encontrado}")

        if puerto_encontrado:
            try:
                ser_conn = serial.Serial(puerto_encontrado, 115200, timeout=1)
                print(f"✅ Conexión serial establecida automáticamente en {puerto_encontrado}.")
                return ser_conn
            except Exception as e:
                print(f"❌ Error al abrir el puerto {puerto_encontrado}: {e}")

        print("⚠️ Advertencia: No se detectó ninguna ESP32 conectada automáticamente.")
        return None

    def show_frame(self, cont):
        frame = self.frames[cont]
        frame.tkraise()
    
    def actualizar_fecha_hora(self):
        now = datetime.datetime.now()
        fecha_hora_str = now.strftime("%d-%m-%Y    %H:%M")
        self.label_fecha_hora.config(text=fecha_hora_str)
        self.after(1000, self.actualizar_fecha_hora)
    
    # Envio de comandos por serial (con reconexión automática)
    def transmitir_comando(self, mensaje):
        # 1. Si no hay conexión, intenta reescanear y reconectar automáticamente
        if self.ser is None or not self.ser.is_open:
            print("🔄 Buscando puerto serial para reconexión automática...")
            self.ser = self.conectar_puerto_automatico()
            if self.ser and self.ser.is_open:
                time.sleep(1.5) # Breve pausa para estabilizar
                print("🔄 Puerto reconectado exitosamente.")
            else:
                raise Exception("No se pudo encontrar el puerto de la ESP32. ¿El USB está conectado?")
        
        # 2. Intentar enviar el dato
        try:
            self.ser.write(f"{mensaje}\n".encode())
            print(f"📡 Dato enviado al puerto: {mensaje}")
            return True
        except Exception as e:
            print(f"❌ Error físico al enviar: {e}")
            # Si falla, destruye el objeto para forzar nueva búsqueda en el siguiente intento
            if self.ser:
                try:
                    self.ser.close()
                except:
                    pass
                self.ser = None
            raise Exception("Se interrumpió la conexión física con el USB.")
    
    def on_closing(self):
        if self.ser and self.ser.is_open:
            self.ser.close()
            print("🔌 Puerto serial liberado correctamente.")
        self.destroy()

# Ejecución de la ventana
ventana = tkinterApp()
ventana.title("Proyecto Robot") 
ventana.geometry('1200x700')
ventana.resizable(False, False)
ventana.mainloop()