#include <Wire.h>
#include "driver/pcnt.h"

#include <WiFi.h>
#include <esp_now.h>

/*======================================================================
  ESP-NOW (Modificado para recibir texto plano de Python)
======================================================================*/

typedef struct {
  float theta1;
  float theta2;
  bool gripper;
} ControlData;

volatile ControlData setpoints = {0.0, 0.0, false};

void OnDataRecv(
  const esp_now_recv_info_t *info,
  const uint8_t *incomingData,
  int len
) {
  // Convertimos los bytes recibidos a un String de C++
  char rxBuffer[256];
  int copyLen = (len < 255) ? len : 255;
  memcpy(rxBuffer, incomingData, copyLen);
  rxBuffer[copyLen] = '\0';
  
  String dataStr = String(rxBuffer);
  dataStr.trim();

  // Buscamos las comas en la cadena recibida (ej: "35.0,90.0,0")
  int comma1 = dataStr.indexOf(',');
  int comma2 = dataStr.indexOf(',', comma1 + 1);

  if (comma1 > 0 && comma2 > 0) {
    setpoints.theta1 = dataStr.substring(0, comma1).toFloat();
    setpoints.theta2 = dataStr.substring(comma1 + 1, comma2).toFloat();
    int gripperVal = dataStr.substring(comma2 + 1).toInt();
    setpoints.gripper = (gripperVal == 1);

    Serial.print("[ESP-NOW Texto] Nuevo Setpoint -> ");
    Serial.print(setpoints.theta1);
    Serial.print(" , ");
    Serial.print(setpoints.theta2);
    Serial.print(" , Gripper: ");
    Serial.println(setpoints.gripper);
  }
}

/*######################################################################

######################################################################*/

// true = usar Monitor Serial
// false = usar ESP-NOW
bool USE_SERIAL_SETPOINTS = false;
float serialTheta1;// = 0.0;
float serialTheta2;// = 0.0;

// Sensores finales de carrera
const int LIMIT_PIN_1 = 23;
const int LIMIT_PIN_2 = 4;

bool limitM1Active = false;
bool limitM2Active = false;


enum RobotState {
  CHECK_HOME,
  SEARCH_HOME,
  SET_ZERO,
  CHECK_HOME_M2, 
  SEARCH_HOME_M2, 
  SET_ZERO_M2,
  CONTROL,
  ERROR_STATE
};

RobotState robotState = CHECK_HOME;

float M1_theta = 0;
int32_t m1_offsetCounts = 0;
bool m1_homed = false;
bool m2_homed = false;

/*######################################################################
# MOTOR 1 - POT
######################################################################*/

//-------------------- Pines --------------------

#define AS5600_ADDR 0x36

#define M1_IN1 18
#define M1_IN2 19

const int POT_PIN = 34;
const int ADC_0_DEG  = 1899;  //1776;
const int ADC_90_DEG = 3329;  //3216;

//-------------------- Control PD --------------------

float M1_Kp = 16;
float M1_Kd = 0.8;
float M1_theta_ref = 0.0;
float m1_error = 0;
float m1_error_prev = 0;

//-------------------- Arranque (Kick Start) --------------------
float theta_prev = 0.0;
float speed_filt = 0;
float stoppedTime = 0;
float theta_hist[4] = {0, 0, 0, 0}; 
uint8_t theta_idx = 0; 
//-------------------- Variables auxiliares --------------------
const int THETA_FILTER_SIZE = 4;
float thetaBuffer[THETA_FILTER_SIZE] = {0};
float thetaSum = 0;
int thetaIndex = 0;
bool thetaFilterInitialized = false;
//-------------------- Kick por nuevo setpoint --------------------
bool m1_kickActive = false;
unsigned long m1_kickStartTime = 0;
const int M1_KICK_PWM = 950;
const unsigned long M1_KICK_TIME = 120000;  // 30 ms
float m1_lastSetpoint = 0.0;
// Diferencia mínima para considerar que llegó un nuevo ángulo
const float M1_SETPOINT_CHANGE = 0.2;


float getAngleM1() {
  int adcValue = analogRead(POT_PIN);
  float angle;
  // ADC menor al punto de 0°
  if (adcValue <= ADC_0_DEG) {
    angle = 0.0;
  }
  // ADC mayor al punto de 90°
  else if (adcValue >= ADC_90_DEG) {
    angle = 90.0;
  }
  // ADC dentro del rango calibrado
  else {
    angle = (float)(adcValue - ADC_0_DEG) *
            90.0 /
            (ADC_90_DEG - ADC_0_DEG);
  }
  return angle;
}
float getAngleM1_Filtered() {

    float theta_raw = getAngleM1();

    // Primera ejecución: llenar todo el buffer con la primera lectura
    if (!thetaFilterInitialized) {
        for (int i = 0; i < THETA_FILTER_SIZE; i++) {
            thetaBuffer[i] = theta_raw;
        }

        thetaSum = theta_raw * THETA_FILTER_SIZE;
        thetaFilterInitialized = true;

        return theta_raw;
    }

    // Quitar muestra antigua
    thetaSum -= thetaBuffer[thetaIndex];

    // Agregar nueva muestra
    thetaBuffer[thetaIndex] = theta_raw;
    thetaSum += theta_raw;

    // Avanzar índice
    thetaIndex++;
    if (thetaIndex >= THETA_FILTER_SIZE) {
        thetaIndex = 0;
    }
    
    // Serial.print(" Th_raw:");
    // Serial.print(theta_raw);

    // Promedio
    return thetaSum / THETA_FILTER_SIZE;
}

void updateMotor1(float dt) {

    // =========================================================
    // POSICIÓN ANGULAR FILTRADA
    // =========================================================

    float theta = round(getAngleM1_Filtered());
    m1_error = M1_theta_ref - theta;

    float delta_theta = theta - theta_prev;
    float speed_deg_s = abs(delta_theta) / dt;
    theta_prev = theta;

    float control = M1_Kp * m1_error + M1_Kd ;

    if (m1_kickActive) {
        if (micros() - m1_kickStartTime >= M1_KICK_TIME) {
            // Terminó el kick
            m1_kickActive = false;
        }
        else {
            if (m1_error > 0) {control = M1_KICK_PWM;}
            else if (m1_error < 0) {control = -M1_KICK_PWM;}
            else {control = 0; m1_kickActive = false;}
        }
    }

    if (!m1_kickActive) {
      // Fricción
      if (abs(m1_error) >= 1) {
        if (control > 0){
          // control = 550; //435;
          if (M1_theta_ref < 15 ) control = 630;
          else if (M1_theta_ref > 15 && M1_theta_ref <= 35) control = 570;
          else if (M1_theta_ref > 35 && M1_theta_ref <= 45) control = 565;
          else if (M1_theta_ref > 45 && M1_theta_ref <= 55) control = 560;

          else control = 550;

        }    
        else if (control < 0){
                control = -195;
        }        
      }
        // Cerca del objetivo
        // else if (abs(m1_error) < 2) {

        //      if (control > 0)
        //          control += 180;

        //      else if (control < 0)
        //          control -= 180;
        // }
      else if(abs(m1_error) == 0) {
        control=0;
      }
    }


    // =========================================================
    // SATURACIÓN
    // =========================================================

    if (m1_kickActive)
        control = constrain(control, -750, 750);
    else
        control = constrain(control, -500, 500);


    // =========================================================
    // PWM
    // =========================================================

    int pwm = abs(control);

    if (control > 0) {

        ledcWrite(M1_IN1, pwm);
        ledcWrite(M1_IN2, 0);

    }
    else if (control < 0) {

        ledcWrite(M1_IN1, 0);
        ledcWrite(M1_IN2, pwm);

    }
    else {

        ledcWrite(M1_IN1, 0);
        ledcWrite(M1_IN2, 0);
    }


    // =========================================================
    // SERIAL
    // =========================================================

    Serial.print("M1| Ref:");Serial.print(M1_theta_ref);
    Serial.print(" Th:");Serial.print(theta);
    Serial.print(" C:"); Serial.print(control);

    // Serial.print(" Err:");Serial.print(m1_error);
    // Serial.print(" delta:");Serial.print(delta_theta);
    // Serial.print(" Vel:");Serial.print(speed_deg_s);
    // Serial.print(" Kick:");    Serial.print(m1_kickActive);
    

}

/*######################################################################
# MOTOR 2 - ENCODER
######################################################################*/

  //-------------------- Encoder --------------------

  #define ENC_A 14 //34
  #define ENC_B 13

  #define PCNT_UNIT_USED PCNT_UNIT_0
  #define CPR 26680 //CPR Original 25064

  //-------------------- Driver --------------------

  #define M2_IN1 26
  #define M2_IN2 27

  //-------------------- Control PD --------------------

  float M2_Kp = 0.005;
  float M2_Kd = 0.0008;
  float M2_theta_ref = 0.0;
  float m2_error = 0;
  float m2_error_prev = 0;
  //-------------------- Filtro derivativo --------------------
  float m2_derivative_filt = 0;
  float alpha = 0.4;
  //-------------------- Arranque (Kick Start) --------------------
  bool m2_kickActive = false;

/*----------------------------------------------------------------------
  Configuración del contador PCNT
----------------------------------------------------------------------*/
 void setupPCNT() {

 pcnt_config_t pcnt_config = {};

 // -------- CANAL 0 (A como pulso, B como control) --------
 pcnt_config.pulse_gpio_num = ENC_A;
 pcnt_config.ctrl_gpio_num  = ENC_B;
 pcnt_config.channel = PCNT_CHANNEL_0;
 pcnt_config.unit = PCNT_UNIT_USED;

 pcnt_config.pos_mode = PCNT_COUNT_INC;
 pcnt_config.neg_mode = PCNT_COUNT_DEC;

 pcnt_config.lctrl_mode = PCNT_MODE_REVERSE;
 pcnt_config.hctrl_mode = PCNT_MODE_KEEP;

 pcnt_config.counter_h_lim = 32767;
 pcnt_config.counter_l_lim = -32768;

 pcnt_unit_config(&pcnt_config);

 // -------- CANAL 1 (B como pulso, A como control) --------
 pcnt_config.pulse_gpio_num = ENC_B;
 pcnt_config.ctrl_gpio_num  = ENC_A;
 pcnt_config.channel = PCNT_CHANNEL_1;

 pcnt_config.pos_mode = PCNT_COUNT_INC;
 pcnt_config.neg_mode = PCNT_COUNT_DEC;

 pcnt_config.lctrl_mode = PCNT_MODE_KEEP;
 pcnt_config.hctrl_mode = PCNT_MODE_REVERSE;

 pcnt_unit_config(&pcnt_config);

 // Filtro (muy importante)
 pcnt_set_filter_value(PCNT_UNIT_USED, 150); // 100–300 recomendado
 pcnt_filter_enable(PCNT_UNIT_USED);

 pcnt_counter_pause(PCNT_UNIT_USED);
 pcnt_counter_clear(PCNT_UNIT_USED);
 pcnt_counter_resume(PCNT_UNIT_USED);
}

/*----------------------------------------------------------------------
  Obtiene posición angular del encoder
----------------------------------------------------------------------*/
float getAngleM2() {
  int16_t count = 0;
  pcnt_get_counter_value(PCNT_UNIT_USED,&count);
  return 360.0 * count / CPR;
}

/*----------------------------------------------------------------------
  Control PD del Motor 2
----------------------------------------------------------------------*/

  float theta_prev_2 =0;
  float  stoppedTime_2 = 0;
//
  void updateMotor2(float dt) {
    float theta = getAngleM2();
    m2_error = M2_theta_ref - theta;
    float derivative_raw = (m2_error - m2_error_prev) / dt;
    m2_derivative_filt = alpha * derivative_raw + (1 - alpha) * m2_derivative_filt;
    float control = M2_Kp * m2_error +M2_Kd * m2_derivative_filt;
    m2_error_prev = m2_error;
    float speed_deg_s = abs(theta - theta_prev_2) / dt; 
    theta_prev_2 = theta;

    // Detector de parada
    if (speed_deg_s < 10.0) {
         stoppedTime_2+= dt;
    } else {
        stoppedTime_2 = 0;
    }
    bool motorStopped = stoppedTime_2 > 0.35;
    bool wantsMove = abs(m2_error) > 4.0;
    // 3. Kick 
    if (wantsMove && motorStopped) { 
      if (control > 0) control = 520;//640 
      else if (control < 0) control = -520; 
    }
    // 4. Fricción (solo si NO hubo kick) 
    else if (abs(m2_error) >= 1) { 
      if (control > 0 ) control = 500; 
      if (control < 0 ) control = -500; 
    }
    else if (abs(m2_error) >= 0.5) { 
      if (control > 0 ) control = 480; 
      if (control < 0 ) control = -480; 
    }
    else if (abs(m2_error) < 0.2) {
      control=0; 
    }
    else if (abs(m2_error) < 0.5) { 
      if (control > 0 ) control += 450; 
      if (control < 0 ) control -= 450; 
    }
    if (wantsMove && motorStopped) {control = constrain(control, -700, 750);}
    else {control = constrain(control, -700, 700);}
    int pwm = abs(control);
    if (control > 0) {
      ledcWrite(M2_IN1, pwm);      // Inversa
      ledcWrite(M2_IN2, 0);
    } else {
      ledcWrite(M2_IN1, 0);    // Directa
      ledcWrite(M2_IN2, pwm);
    }

    Serial.print("  M2| Ref: ");    Serial.print(M2_theta_ref);
    Serial.print("  | C: ");    Serial.print(control);
    Serial.print("  | pwm: ");     Serial.print(pwm);
    // Serial.print("  |Theta_d: ");
    // Serial.print(M2_theta_ref);
    Serial.print("  |SFC: "); Serial.println(limitM2Active);
  }


/*======================================================================

======================================================================*/
void readSerialSetpoints() {
  if (Serial.available()) {

    String data = Serial.readStringUntil('\n');

    int comma1 = data.indexOf(',');
    int comma2 = data.indexOf(',', comma1 + 1);

    if (comma1 > 0 && comma2 > 0) {

      serialTheta1 =
          data.substring(0, comma1).toFloat();

      serialTheta2 =
          data.substring(comma1 + 1, comma2).toFloat();

      // Tercer dato recibido pero NO utilizado
      bool serialGripper =
          data.substring(comma2 + 1).toInt();

      Serial.print("[SERIAL] Nuevo Setpoint -> ");
      Serial.print(serialTheta1);
      Serial.print(" , ");
      Serial.print(serialTheta2);
      Serial.print(" , Gripper ignorado: ");
      Serial.println(serialGripper);
    }
  }
}

/*======================================================================
  TIEMPO DE CONTROL
======================================================================*/
const float dt = 0.005;   // 200 Hz
unsigned long lastControlTime = 0;
/*======================================================================
  SETUP
======================================================================*/

void setup() {

  Serial.begin(115200);
  // ESP-NOW
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error ESP-NOW");
    return;
  }
  esp_now_register_recv_cb(OnDataRecv);
  
  //POT
  analogReadResolution(12);
  analogSetPinAttenuation(POT_PIN, ADC_11db);
  // Encoder
  pinMode(ENC_A, INPUT);
  pinMode(ENC_B, INPUT);
  setupPCNT();

  // Motor 1
  pinMode(M1_IN1, OUTPUT);
  pinMode(M1_IN2, OUTPUT);
  ledcAttach(M1_IN1, 900, 10);
  ledcAttach(M1_IN2, 900, 10);
  // Motor 2
  pinMode(M2_IN1, OUTPUT);
  pinMode(M2_IN2, OUTPUT);
  ledcAttach(M2_IN1, 20000, 10);
  ledcAttach(M2_IN2, 20000, 10);
  //SFC
  pinMode(LIMIT_PIN_1, INPUT_PULLDOWN);
  pinMode(LIMIT_PIN_2, INPUT_PULLDOWN);

  lastControlTime = micros();
  Serial.println("Dual Motor PD Control @ 200 Hz Ready");
  float theta0 = M1_theta;
  for (int i = 0; i < 4; i++) { theta_hist[i] = theta0; }
}

/*======================================================================
  LOOP
======================================================================*/
int i_aux=0;


void loop() {


  unsigned long now = micros();

  //==========================================================
  // Lectura de sensores
  //==========================================================
  limitM1Active = (digitalRead(LIMIT_PIN_1) == HIGH);
  limitM2Active = (digitalRead(LIMIT_PIN_2) == HIGH);

  //Serial.print("M1: "); Serial.print(limitM1Active); Serial.print(" M2: "); Serial.println(limitM2Active);
  

  M1_theta = getAngleM1();

  //==========================================================
  // Actualización de referencias (ESP-NOW o Serial)
  //==========================================================
  if (USE_SERIAL_SETPOINTS) {

    readSerialSetpoints();

    M2_theta_ref = serialTheta1;
    M1_theta_ref = serialTheta2;

  } 
  else {
    ControlData ref;
    memcpy(
      &ref,
      (const void*)&setpoints,
      sizeof(setpoints)
    );

    M2_theta_ref = ref.theta1;
    M1_theta_ref = ref.theta2;
  }

  // =========================================================
  // Detectar NUEVO SETPOINT para Motor 1
  // =========================================================

  if (abs(M1_theta_ref - m1_lastSetpoint) > M1_SETPOINT_CHANGE) {

      // Guardar nuevo setpoint
      m1_lastSetpoint = M1_theta_ref;

      // Activar kick
      m1_kickActive = true;
      m1_kickStartTime = micros();

      // Reiniciar variables relacionadas con el control

  }

  switch (robotState) {

    //--------------------------------------------------------
    // Verificar HOME Motor 1
    //--------------------------------------------------------
    case CHECK_HOME:
    //  robotState = CONTROL;
      if (abs(M1_theta)==0) {

         Serial.println("HOME M1 detectado");
         robotState = SET_ZERO;

      } else {
         Serial.println("Buscando HOME M1");
         robotState = SEARCH_HOME;
      }


     break;

    //--------------------------------------------------------
    // Buscar HOME Motor 1
    //--------------------------------------------------------
    case SEARCH_HOME:
      M1_theta_ref = 0.0;
      if (abs(M1_theta) > 1.0) {
        if (i_aux <= 30) {
          ledcWrite(M1_IN1, 0);
          ledcWrite(M1_IN2, 690);
          i_aux++;
        } 
        else {
          updateMotor1(dt);

        }

      } 
      else {
        ledcWrite(M1_IN1, 0);
        ledcWrite(M1_IN2, 0);

        Serial.println("HOME M1 encontrado");

        robotState = SET_ZERO;
      }

      break;

    //--------------------------------------------------------
    // Referenciar Motor 1
    //--------------------------------------------------------
    case SET_ZERO:

      ledcWrite(M1_IN1, 0);
      ledcWrite(M1_IN2, 0);

      delay(450);

      m1_error = 0;
      m1_error_prev = 0;
      m1_kickActive = false;

      m1_homed = true;

      Serial.println("Motor 1 referenciado");

      // Pasar al homing del Motor 2
      //robotState = CHECK_HOME_M2;
      robotState = CHECK_HOME_M2;

      break;

    //--------------------------------------------------------
    // Verificar HOME Motor 2
    //--------------------------------------------------------
    case CHECK_HOME_M2:

      if (limitM2Active) {

        Serial.println("HOME M2 detectado");
        robotState = SET_ZERO_M2;

      } else {

        Serial.println("Buscando HOME M2");
        robotState = SEARCH_HOME_M2;
      }

      break;

    //--------------------------------------------------------
    // Buscar HOME Motor 2
    //--------------------------------------------------------
    case SEARCH_HOME_M2:

    if (!limitM2Active) {

      // Movimiento hacia HOME
      ledcWrite(M2_IN1, 0);
      ledcWrite(M2_IN2, 380);

    } else {

      ledcWrite(M2_IN1, 0);
      ledcWrite(M2_IN2, 0);

      Serial.println("HOME M2 encontrado");

      robotState = SET_ZERO_M2;
    }

    break;

    //--------------------------------------------------------
    // Referenciar Motor 2
    //--------------------------------------------------------
    case SET_ZERO_M2:

    ledcWrite(M2_IN1, 0);
    ledcWrite(M2_IN2, 0);

    delay(450);

    // Reiniciar el contador del encoder incremental
    pcnt_counter_pause(PCNT_UNIT_USED);
    pcnt_counter_clear(PCNT_UNIT_USED);
    pcnt_counter_resume(PCNT_UNIT_USED);

    // Reiniciar variables del controlador
    m2_error = 0;
    m2_error_prev = 0;
    m2_derivative_filt = 0;

    m2_homed = true;

    Serial.println("Motor 2 referenciado");
    
    robotState = CONTROL;

    break;
    //--------------------------------------------------------
    // Control normal
    //--------------------------------------------------------
    case CONTROL:

      if (now - lastControlTime >= 5000) {

        lastControlTime += 5000;

        updateMotor1(dt);
        updateMotor2(dt);
      }

      break;

    //--------------------------------------------------------
    // Error
    //--------------------------------------------------------
    case ERROR_STATE:

      ledcWrite(M1_IN1, 0);
      ledcWrite(M1_IN2, 0);

      ledcWrite(M2_IN1, 0);
      ledcWrite(M2_IN2, 0);

      break;
  }


}