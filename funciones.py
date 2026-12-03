import tkinter as tk
from tkinter import ttk
from PIL import Image, ImageTk
import math


#Para cargar una imagen
def mostrar_imagen(frame, ruta_imagen, tamano, relx, rely, backg):
    try:
        imagen = Image.open(ruta_imagen)
        imagen = imagen.resize(tamano)
        foto = ImageTk.PhotoImage(imagen)
        label_imagen = ttk.Label(frame, image=foto, background=backg)
        label_imagen.image = foto  # Guarda la referencia a PhotoImage
        label_imagen.place(relx=relx, rely=rely)
    except FileNotFoundError:
        print(f"Error: No se encontró la imagen en {ruta_imagen}")
        
# --- DERECHA ---
def flecha_derecha_button(parent, ancho, alto, color_flecha, texto, comando, fondo):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=fondo)
    puntos = [
        ancho * 0.1, alto * 0.3, ancho * 0.1, alto * 0.7, ancho * 0.7, alto * 0.7,
        ancho * 0.7, alto * 0.9, ancho * 1.0, alto * 0.5, ancho * 0.7, alto * 0.1,
        ancho * 0.7, alto * 0.3
    ]
    canvas.create_polygon(puntos, fill=color_flecha)
    canvas.create_text(ancho * 0.4, alto * 0.5, text=texto, font=("Helvetica", 12, "bold"), fill="white")
    canvas.bind("<Button-1>", lambda event: comando())
    return canvas

# --- IZQUIERDA  ---
def flecha_izquierda_button(parent, ancho, alto, color_flecha, texto, comando, fondo):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=fondo)
    puntos = [
        ancho * 0.9, alto * 0.3, ancho * 0.9, alto * 0.7, ancho * 0.3, alto * 0.7,
        ancho * 0.3, alto * 0.9, ancho * 0.0, alto * 0.5, ancho * 0.3, alto * 0.1,
        ancho * 0.3, alto * 0.3
    ]
    canvas.create_polygon(puntos, fill=color_flecha)
    canvas.create_text(ancho * 0.6, alto * 0.5, text=texto, font=("Helvetica", 12, "bold"), fill="white")
    canvas.bind("<Button-1>", lambda event: comando())
    return canvas

# --- ARRIBA ---
def flecha_arriba_button(parent, ancho, alto, color_flecha, texto, comando, fondo):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=fondo)
    puntos = [
        ancho * 0.3, alto * 0.9, ancho * 0.7, alto * 0.9, ancho * 0.7, alto * 0.3,
        ancho * 0.9, alto * 0.3, ancho * 0.5, alto * 0.0, ancho * 0.1, alto * 0.3,
        ancho * 0.3, alto * 0.3
    ]
    canvas.create_polygon(puntos, fill=color_flecha)
    canvas.create_text(ancho * 0.5, alto * 0.6, text=texto, font=("Helvetica", 12, "bold"), fill="white")
    canvas.bind("<Button-1>", lambda event: comando())
    return canvas

# --- ABAJO ---
def flecha_abajo_button(parent, ancho, alto, color_flecha, texto, comando, fondo):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=fondo)
    puntos = [
        ancho * 0.3, alto * 0.1, ancho * 0.7, alto * 0.1, ancho * 0.7, alto * 0.7,
        ancho * 0.9, alto * 0.7, ancho * 0.5, alto * 1.0, ancho * 0.1, alto * 0.7,
        ancho * 0.3, alto * 0.7
    ]
    canvas.create_polygon(puntos, fill=color_flecha)
    canvas.create_text(ancho * 0.5, alto * 0.4, text=texto, font=("Helvetica", 12, "bold"), fill="white")
    canvas.bind("<Button-1>", lambda event: comando())
    return canvas

# --- DIAGONAL SUPERIOR IZQUIERDA (NW) ---
def flecha_nw_button(parent, ancho, alto, color_flecha, texto, comando, fondo):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=fondo)
    puntos = [
        ancho * 0.1, alto * 0.1, ancho * 0.1, alto * 0.5, ancho * 0.25, alto * 0.35,
        ancho * 0.65, alto * 0.75, ancho * 0.75, alto * 0.65, ancho * 0.35, alto * 0.25,
        ancho * 0.5, alto * 0.1
    ]
    canvas.create_polygon(puntos, fill=color_flecha)
    canvas.create_text(ancho * 0.6, alto * 0.6, text=texto, font=("Helvetica", 10, "bold"), fill="white")
    canvas.bind("<Button-1>", lambda event: comando())
    return canvas

# --- DIAGONAL SUPERIOR DERECHA (NE) ---
def flecha_ne_button(parent, ancho, alto, color_flecha, texto, comando, fondo):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=fondo)
    puntos = [
        ancho * 0.9, alto * 0.1, ancho * 0.5, alto * 0.1, ancho * 0.65, alto * 0.25,
        ancho * 0.25, alto * 0.65, ancho * 0.35, alto * 0.75, ancho * 0.75, alto * 0.35,
        ancho * 0.9, alto * 0.5
    ]
    canvas.create_polygon(puntos, fill=color_flecha)
    canvas.create_text(ancho * 0.4, alto * 0.6, text=texto, font=("Helvetica", 10, "bold"), fill="white")
    canvas.bind("<Button-1>", lambda event: comando())
    return canvas

# --- DIAGONAL INFERIOR IZQUIERDA (SW) ---
def flecha_sw_button(parent, ancho, alto, color_flecha, texto, comando, fondo):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=fondo)
    puntos = [
        ancho * 0.1, alto * 0.9, ancho * 0.5, alto * 0.9, ancho * 0.35, alto * 0.75,
        ancho * 0.75, alto * 0.35, ancho * 0.65, alto * 0.25, ancho * 0.25, alto * 0.65,
        ancho * 0.1, alto * 0.5
    ]
    canvas.create_polygon(puntos, fill=color_flecha)
    canvas.create_text(ancho * 0.6, alto * 0.4, text=texto, font=("Helvetica", 10, "bold"), fill="white")
    canvas.bind("<Button-1>", lambda event: comando())
    return canvas

# --- DIAGONAL INFERIOR DERECHA (SE) ---
def flecha_se_button(parent, ancho, alto, color_flecha, texto, comando, fondo):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=fondo)
    puntos = [
        ancho * 0.9, alto * 0.9, ancho * 0.9, alto * 0.5, ancho * 0.75, alto * 0.65,
        ancho * 0.35, alto * 0.25, ancho * 0.25, alto * 0.35, ancho * 0.65, alto * 0.75,
        ancho * 0.5, alto * 0.9
    ]
    canvas.create_polygon(puntos, fill=color_flecha)
    canvas.create_text(ancho * 0.4, alto * 0.4, text=texto, font=("Helvetica", 10, "bold"), fill="white")
    canvas.bind("<Button-1>", lambda event: comando())
    return canvas




def flecha_antihor(parent, ancho, alto, color, texto, comando, bg):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=bg)
    
    cx, cy = ancho / 2, alto / 2
    R_ext, grosor = min(ancho, alto) * 0.45, min(ancho, alto) * 0.15
    R_int = R_ext - grosor
    
    angulos = [-math.pi/2 + (1.25 * math.pi * i / 20) for i in range(21)] 

    puntos = []
    
    for a in angulos: 
        puntos.extend([cx + R_ext * math.cos(a), cy - R_ext * math.sin(a)])

    fin = angulos[-1] # Ángulo final
    vec_r = (math.cos(fin), math.sin(fin))
    vec_t = (-math.sin(fin), math.cos(fin))
    
    puntos.extend([
        cx + (R_ext + grosor * 0.6) * vec_r[0],      cy - (R_ext + grosor * 0.6) * vec_r[1],
        cx + (R_int + grosor * 0.5) * vec_r[0] + (grosor * 2.5) * vec_t[0], # La punta se proyecta en la tangente
        cy - (R_int + grosor * 0.5) * vec_r[1] - (grosor * 2.5) * vec_t[1], # (Ojo con el signo Y en pantalla)
        cx + (R_int - grosor * 0.6) * vec_r[0],      cy - (R_int - grosor * 0.6) * vec_r[1]
    ])

    for a in reversed(angulos): 
        puntos.extend([cx + R_int * math.cos(a), cy - R_int * math.sin(a)])

    canvas.create_polygon(puntos, fill=color, smooth=True)
    canvas.create_text(cx, cy, text=texto, font=("Helvetica", 20, "bold"), fill="black")
    canvas.bind("<Button-1>", lambda e: comando())
    return canvas


def flecha_hor(parent, ancho, alto, color, texto, comando, bg):
    canvas = tk.Canvas(parent, width=ancho, height=alto, highlightthickness=0, bg=bg)

    cx, cy = ancho / 2, alto / 2
    R_ext, grosor = min(ancho, alto) * 0.45, min(ancho, alto) * 0.15
    R_int = R_ext - grosor
    angulos = [-math.pi/2 + (1.25 * math.pi * i / 20) for i in range(21)] 
    puntos = []
    
    for a in angulos:
        puntos.extend([cx - R_ext * math.cos(a), cy - R_ext * math.sin(a)])
        
    fin = angulos[-1]
    vec_r = (math.cos(fin), math.sin(fin))
    vec_t = (-math.sin(fin), math.cos(fin))
    p1_x = cx - (R_ext + grosor * 0.6) * vec_r[0] # Se resta el componente X
    p1_y = cy - (R_ext + grosor * 0.6) * vec_r[1] # Y se mantiene igual
    
    p2_x = cx - ((R_int + grosor * 0.5) * vec_r[0] + (grosor * 2.5) * vec_t[0])
    p2_y = cy - (R_int + grosor * 0.5) * vec_r[1] - (grosor * 2.5) * vec_t[1]
    p3_x = cx - (R_int - grosor * 0.6) * vec_r[0] # Se resta el componente X
    p3_y = cy - (R_int - grosor * 0.6) * vec_r[1] # Y se mantiene igual
    puntos.extend([p1_x, p1_y, p2_x, p2_y, p3_x, p3_y])

    for a in reversed(angulos):
        puntos.extend([cx - R_int * math.cos(a), cy - R_int * math.sin(a)])

    canvas.create_polygon(puntos, fill=color, smooth=True)
    canvas.create_text(cx, cy, text=texto, font=("Helvetica", 20, "bold"), fill="black")
    canvas.bind("<Button-1>", lambda e: comando())
    
    return canvas


def boton_principal(parent, w, h, color_flecha, texto, comando, fondo):
    canvas_fig = tk.Canvas(parent, width=w, height=h, highlightthickness=0, bg = fondo)
    tag_capsula = "capsula"
    tag_text = "texto"

    # Coordenadas para la flecha que apunta a la derecha
    punto1=[0,h/4,w/4,3*h/4]
    punto2=[w/8,h/4,7*w/8,3*h/4]
    punto3=[3*w/4,h/4,w,3*h/4]

    canvas_fig.create_arc(*punto1,start=90, extent=180, fill="#e2b6fe", 
                            outline="#e2b6fe", tags=tag_capsula)
    canvas_fig.create_rectangle(*punto2, fill="#e2b6fe", outline="#e2b6fe",tags=tag_capsula)
    canvas_fig.create_arc(*punto3,start=-90, extent=180, fill="#e2b6fe", outline="#e2b6fe",tags=tag_capsula)
    canvas_fig.create_text(w/2, h/2, text=texto, font=("Helvetica", 18, "bold"), fill="black", tags=tag_text)
    
    def cambiar_color_entrada(evento):
        canvas_fig.itemconfig(tag_capsula, fill="#f1d3ff", outline="#f1d3ff")
        
    def cambiar_color_salida(evento):
        canvas_fig.itemconfig(tag_capsula, fill="#e2b6fe", outline="#e2b6fe")
    canvas_fig.bind("<Button-1>", lambda event: comando())  # Simula un clic de botón
    canvas_fig.tag_bind(tag_capsula, "<Enter>", cambiar_color_entrada)
    canvas_fig.tag_bind(tag_capsula, "<Leave>", cambiar_color_salida)
    return canvas_fig

