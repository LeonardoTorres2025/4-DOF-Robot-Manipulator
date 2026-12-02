#include <WiFi.h>
#include <esp_now.h>

// ============================================================
// DIRECCIONES MAC DE LAS PCB RECEPTORAS
// ============================================================

// PCB A
uint8_t macPCB_A[] = {
  0x00, 0x70, 0x07, 0xA3, 0xB4, 0x84
};

// PCB B
uint8_t macPCB_B[] = {
  0x8C, 0x94, 0xDF, 0x8B, 0x3D, 0x20
};

// ============================================================
// VARIABLES
// ============================================================

// Letra de la PCB seleccionada
char selectedPCB;

// Apuntador a la direccion MAC seleccionada
uint8_t* selectedMAC;

// Variables recibidas desde el puerto serial
float theta1;
float theta2;
bool gripper;

// ============================================================
// OBTENER MAC SEGUN LA PCB
// ============================================================
uint8_t* getPCB_MAC(char pcb) {

  switch (pcb) {

    case 'A':
    case 'a':
      return macPCB_A;

    case 'B':
    case 'b':
      return macPCB_B;

    default:
      return nullptr;
  }
}

// ============================================================
// AGREGAR PCB COMO PEER
// ============================================================
void addPeer(uint8_t* mac) {

  // Evitar agregar nuevamente una PCB registrada
  if (esp_now_is_peer_exist(mac)) {
    Serial.println("El peer ya estaba agregado.");
    return;
  }

  // Crear y limpiar la estructura del peer
  esp_now_peer_info_t peerInfo = {};

  // Copiar la direccion MAC
  memcpy(peerInfo.peer_addr, mac, 6);

  // Usar el canal WiFi actual
  peerInfo.channel = 0;

  // Comunicacion sin cifrado
  peerInfo.encrypt = false;

  // Agregar PCB como peer
  esp_err_t result = esp_now_add_peer(&peerInfo);

  if (result == ESP_OK) {
    Serial.println("Peer agregado correctamente.");
  }
  else {
    Serial.print("Error agregando peer. Codigo: ");
    Serial.println(result);
  }
}

// ============================================================
// CALLBACK DE CONFIRMACION DE ENVIO
// ============================================================
void OnDataSent(const wifi_tx_info_t* info,
                esp_now_send_status_t status) {

  Serial.print("ESP-NOW -> ");

  if (status == ESP_NOW_SEND_SUCCESS) {
    Serial.println("ENVIO OK");
  }
  else {
    Serial.println("ERROR DE ENTREGA");
  }
}

// ============================================================
// SETUP
// ============================================================
void setup() {

  // Iniciar comunicacion serial
  Serial.begin(115200);

  // Configurar el tiempo maximo que readStringUntil esperara
  Serial.setTimeout(100);

  // Espera breve para iniciar el monitor serial
  delay(1000);

  Serial.println();
  Serial.println("=================================");
  Serial.println("INICIANDO ESP32 MAESTRA");
  Serial.println("=================================");

  // Configurar WiFi en modo estacion
  WiFi.mode(WIFI_STA);

  // Mostrar la MAC de la ESP32 maestra
  Serial.print("MAC de la ESP32 maestra: ");
  Serial.println(WiFi.macAddress());

  // Inicializar ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("ERROR: No se pudo inicializar ESP-NOW.");
    return;
  }

  Serial.println("ESP-NOW inicializado correctamente.");

  // Registrar callback de confirmacion
  esp_now_register_send_cb(OnDataSent);

  // Agregar las dos PCB receptoras
  Serial.println();
  Serial.println("Agregando PCB A:");
  addPeer(macPCB_A);

  Serial.println("Agregando PCB B:");
  addPeer(macPCB_B);

  // Mostrar instrucciones
  Serial.println();
  Serial.println("=================================");
  Serial.println("ESP32 MAESTRA PREPARADA");
  Serial.println("=================================");
  Serial.println("Formato de entrada por Serial:");
  Serial.println("A,Angulo1,Angulo2,Gripper");
  Serial.println("B,Angulo1,Angulo2,Gripper");
  Serial.println();
  Serial.println("Ejemplos:");
  Serial.println("A,35,90,0");
  Serial.println("B,-33,0,1");
  Serial.println();
  Serial.println("Formato enviado por ESP-NOW:");
  Serial.println("Angulo1,Angulo2,Gripper");
  Serial.println();
}

// ============================================================
// LOOP
// ============================================================
void loop() {

  // Verificar si existen datos disponibles
  if (Serial.available() > 0) {

    // Leer hasta encontrar un salto de linea
    String input = Serial.readStringUntil('\n');

    // Eliminar espacios y caracteres adicionales
    input.trim();

    // Ignorar mensajes vacios
    if (input.length() == 0) {
      return;
    }

    // ========================================================
    // BUSCAR LAS TRES COMAS
    //
    // Entrada esperada:
    // A,35,90,0
    // ========================================================

    int comma1 = input.indexOf(',');
    int comma2 = input.indexOf(',', comma1 + 1);
    int comma3 = input.indexOf(',', comma2 + 1);

    // Verificar que existan las tres comas
    if (comma1 == -1 ||
        comma2 == -1 ||
        comma3 == -1) {

      Serial.println();
      Serial.println("ERROR: Formato incorrecto.");
      Serial.println("Use: A,35,90,0");
      return;
    }

    // Verificar que no existan comas adicionales
    int comma4 = input.indexOf(',', comma3 + 1);

    if (comma4 != -1) {
      Serial.println();
      Serial.println("ERROR: Existen demasiados datos.");
      Serial.println("Use: A,35,90,0");
      return;
    }

    // ========================================================
    // EXTRAER LOS DATOS
    // ========================================================

    String pcbString =
      input.substring(0, comma1);

    String theta1String =
      input.substring(comma1 + 1, comma2);

    String theta2String =
      input.substring(comma2 + 1, comma3);

    String gripperString =
      input.substring(comma3 + 1);

    // Eliminar posibles espacios
    pcbString.trim();
    theta1String.trim();
    theta2String.trim();
    gripperString.trim();

    // Verificar que ningun campo este vacio
    if (pcbString.length() == 0 ||
        theta1String.length() == 0 ||
        theta2String.length() == 0 ||
        gripperString.length() == 0) {

      Serial.println();
      Serial.println("ERROR: Uno o varios campos estan vacios.");
      Serial.println("Use: A,35,90,0");
      return;
    }

    // ========================================================
    // IDENTIFICAR LA PCB DE DESTINO
    // ========================================================

    selectedPCB = pcbString.charAt(0);
    selectedMAC = getPCB_MAC(selectedPCB);

    if (selectedMAC == nullptr) {
      Serial.println();
      Serial.print("ERROR: PCB desconocida: ");
      Serial.println(selectedPCB);
      Serial.println("Utilice solamente A o B.");
      return;
    }

    // ========================================================
    // CONVERTIR LOS DATOS
    // ========================================================

    theta1 = theta1String.toFloat();
    theta2 = theta2String.toFloat();

    int gripperValue = gripperString.toInt();

    // Comprobar que el gripper sea 0 o 1
    if (gripperValue != 0 && gripperValue != 1) {
      Serial.println();
      Serial.println("ERROR: El gripper debe ser 0 o 1.");
      return;
    }

    gripper = (gripperValue == 1);

    // ========================================================
    // CONSTRUIR MENSAJE DE TEXTO PARA ESP-NOW
    //
    // Entrada por Serial:
    // A,35,90,0
    //
    // Mensaje enviado:
    // 35.00,90.00,0
    // ========================================================

    char mensaje[100];

    snprintf(
      mensaje,
      sizeof(mensaje),
      "%.2f,%.2f,%d",
      theta1,
      theta2,
      gripper ? 1 : 0
    );

    // ========================================================
    // MOSTRAR DATOS PROCESADOS
    // ========================================================

    Serial.println();
    Serial.println("------ DATOS PROCESADOS ------");

    Serial.print("PCB destino: ");
    Serial.println(selectedPCB);

    Serial.print("Theta 1: ");
    Serial.println(theta1, 2);

    Serial.print("Theta 2: ");
    Serial.println(theta2, 2);

    Serial.print("Gripper: ");
    Serial.println(gripper ? 1 : 0);

    Serial.print("Texto por enviar: ");
    Serial.println(mensaje);

    Serial.print("Longitud del mensaje: ");
    Serial.print(strlen(mensaje) + 1);
    Serial.println(" bytes");

    // ========================================================
    // ENVIAR TEXTO A LA PCB CORRESPONDIENTE
    //
    // Se incluye +1 para enviar tambien el caracter '\0'
    // que marca el final de la cadena.
    // ========================================================

    esp_err_t result = esp_now_send(
      selectedMAC,
      reinterpret_cast<const uint8_t*>(mensaje),
      strlen(mensaje) + 1
    );

    // Comprobar si la solicitud de envio fue aceptada
    if (result == ESP_OK) {
      Serial.print("Solicitud de envio aceptada para PCB ");
      Serial.println(selectedPCB);
    }
    else {
      Serial.print("Error en esp_now_send. Codigo: ");
      Serial.println(result);
    }
  }
}