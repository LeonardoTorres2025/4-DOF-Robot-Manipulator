#include "driver/pcnt.h"
#include <WiFi.h>
#include <esp_now.h>
#include <ESP32Servo.h>

/*======================================================================
  ESTRUCTURA DE DATOS Y ESP-NOW (Modificado para recibir texto plano de Python)
======================================================================*/
typedef struct {
  float theta1;
  float theta2;
  bool gripper; // false = abierto, true = cerrado
} ControlData;

volatile ControlData setpoints = {0.0, 0.0, false};

/*======================================================================
  CONFIGURACIÓN GENERAL
======================================================================*/
// true = usar Monitor Serial
// false = usar ESP-NOW
bool USE_SERIAL_SETPOINTS = false;

float serialTheta1 = 0.0;
float serialTheta2 = 0.0;
bool serialGripper = false; // Estado recibido por Serial

bool limitM1Active = false;
const int LIMIT_PIN_1 = 23;

enum RobotState {
  CHECK_HOME,
  SEARCH_HOME,
  SET_ZERO,
  CONTROL,
  ERROR_STATE
};

RobotState robotState = CHECK_HOME;

float M1_theta = 0;
int32_t m1_offsetCounts = 0;
bool m1_homed = false;

/*======================================================================
  GRIPPER (SERVOMOTOR)
======================================================================*/
#define GRIPPER_PIN 22

Servo gripperServo;

const int GRIPPER_OPEN_ANGLE  = 0;   // Ángulo abierto
const int GRIPPER_CLOSE_ANGLE = 35;  // Ángulo cerrado

bool lastGripperState = false; // Inicia coincidiendo con GRIPPER_OPEN_ANGLE (false)

void updateGripper(bool closeGripper) {
  // Solo actúa si el estado solicitado cambia (detección de flanco)
  if (closeGripper != lastGripperState) {
    lastGripperState = closeGripper;

    if (closeGripper) {
      gripperServo.write(GRIPPER_CLOSE_ANGLE);
      Serial.println("[GRIPPER] -> CERRADO");
    } else {
      gripperServo.write(GRIPPER_OPEN_ANGLE);
      Serial.println("[GRIPPER] -> ABIERTO");
    }
  }
}


/*======================================================================
  CALLBACK DE ESP-NOW (Procesa texto plano: theta1,theta2,gripper)
======================================================================*/
void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len) {
  // Convertimos los bytes recibidos por ESP-NOW a un String de C++ de manera segura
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

    if (!USE_SERIAL_SETPOINTS) {
      updateGripper(setpoints.gripper);
    }

    Serial.print("[ESP-NOW Texto] Nuevo Setpoint -> ");
    Serial.print(setpoints.theta1);
    Serial.print(" , ");
    Serial.print(setpoints.theta2);
    Serial.print(" , Gripper: ");
    Serial.println(setpoints.gripper);
  }
}
/*======================================================================
  MOTOR 1 - ENCODER Y CONTROL PD GDL 3
======================================================================*/
#define ENC1_A 13
#define ENC1_B 14
#define PCNT1_UNIT_USED PCNT_UNIT_1
#define CPR1 8584

#define M1_IN1 26
#define M1_IN2 27

// float M1_Kp = 15;
// float M1_Kd = 1.2;
float M1_Kp = 40;
float M1_Kd = 0.0;
float M1_theta_ref = 0.0;

float m1_error = 0;
float m1_error_prev = 0;
float m1_derivative_filt = 0;
float alpha1 = 0.4;

bool m1_kickActive = false;
const int M1_PWM_START = 600;
const int M1_PWM_RUN   = 500;

// ====== Kick inteligente M1 ====== 
//bool m1_kickActive = false; 
unsigned long m1_kickStart = 0; 
unsigned long m1_lastKick = 0; 
float theta_prev = 0.0; 
float theta_dot_filt = 0.0; 
const float M1_VEL_STOP = 0.5; // deg/s 
const float M1_ERR_KICK = 0.3; // deg 
const int M1_KICK_TIME = 30; // ms 
const int M1_KICK_REARM = 100; // ms
float stoppedTime = 0;

void setupPCNT1() {
  pcnt_config_t pcnt_config = {};
  pcnt_config.pulse_gpio_num = ENC1_A;
  pcnt_config.ctrl_gpio_num  = ENC1_B;
  pcnt_config.channel        = PCNT_CHANNEL_0;
  pcnt_config.unit           = PCNT1_UNIT_USED;
  pcnt_config.pos_mode       = PCNT_COUNT_INC;
  pcnt_config.neg_mode       = PCNT_COUNT_DEC;
  pcnt_config.lctrl_mode     = PCNT_MODE_REVERSE;
  pcnt_config.hctrl_mode     = PCNT_MODE_KEEP;
  pcnt_config.counter_h_lim  = 32767;
  pcnt_config.counter_l_lim  = -32768;

  pcnt_unit_config(&pcnt_config);
  pcnt_set_filter_value(PCNT1_UNIT_USED, 100);
  pcnt_filter_enable(PCNT1_UNIT_USED);
  pcnt_counter_pause(PCNT1_UNIT_USED);
  pcnt_counter_clear(PCNT1_UNIT_USED);
  pcnt_counter_resume(PCNT1_UNIT_USED);
}

float getAngleM1() {
  int16_t count = 0;
  pcnt_get_counter_value(PCNT1_UNIT_USED, &count);  
  return -360.0 * count / CPR1;
}

  void updateMotor1(float dt) {
    float theta = getAngleM1();
    m1_error = M1_theta_ref - theta;
    
    float control = M1_Kp * m1_error + M1_Kd * m1_derivative_filt;
    m1_error_prev = m1_error;
    
    float speed_deg_s = abs(theta - theta_prev) / dt; 
    theta_prev = theta;
    theta_dot_filt = 0.2 * speed_deg_s + 0.8 * theta_dot_filt;


    // Detector de parada
    if (speed_deg_s < 10.0) {
        stoppedTime += dt;
    } else {
        stoppedTime = 0;
    }

    bool motorStopped = stoppedTime > 0.35;
    bool wantsMove = abs(m1_error) > 4.0;


    // 3. Kick 
    if (wantsMove && motorStopped) { 
      if (control > 0) control = 765;//640 
      else if (control < 0) control = -690; 
    }
    // 4. Fricción (solo si NO hubo kick) 
    else if (abs(m1_error) >= 0.5) { 
      if (control > 0 ) control = 500; 
      if (control < 0 ) control = -350; 
    }
    else if (abs(m1_error) == 0) { 
    }
    else if (abs(m1_error) < 0.5) { 
      if (control > 0 ) control += 260; 
      if (control < 0 ) control -= 240; 
    }

    if (wantsMove && motorStopped) {control = constrain(control, -700, 750);}
    else {control = constrain(control, -400, 500);}


    int pwm = abs(control);

    // if (control > 0) {
    //   ledcWrite(M1_IN1, pwm);
    //   ledcWrite(M1_IN2, 0);
    // } else {
    //   ledcWrite(M1_IN1, 0);
    //   ledcWrite(M1_IN2, pwm);
    // }

    if (control > 0) {
      ledcWrite(M1_IN1, 0);
      ledcWrite(M1_IN2, pwm);
    } else {
      ledcWrite(M1_IN1, pwm);
      ledcWrite(M1_IN2, 0);
    }

    Serial.print("M1| Ref:"); Serial.print(M1_theta_ref);
    // Serial.print(" Th:"); Serial.print(theta);
    // Serial.print(" Err:"); Serial.print(m1_error);
    // Serial.print(" Vel:"); Serial.print(speed_deg_s);
    // Serial.print(" Vel_f:"); Serial.print(theta_dot_filt);
    // Serial.print(" C:"); Serial.print(control);
    // Serial.print(" Kick:"); Serial.print(m1_kickActive);
  }



/*======================================================================
  MOTOR 2 - ENCODER Y CONTROL PD
======================================================================*/
#define ENC_A 34
#define ENC_B 35
#define PCNT_UNIT_USED PCNT_UNIT_0
#define CPR 15540 // 15298

#define M2_IN1 18
#define M2_IN2 19

// float M2_Kp = 0.005;
// float M2_Kd = 0.00024;

float M2_Kp = 0.005;
float M2_Kd = 0.0008;
float M2_theta_ref = 0.0;

float m2_error = 0;
float m2_error_prev = 0;
float m2_derivative_filt = 0;
float alpha = 0.4;

bool m2_kickActive = false;
const int M2_PWM_START = 670;
const int M2_PWM_RUN   = 500;

void setupPCNT() {
  pcnt_config_t pcnt_config = {};
  pcnt_config.pulse_gpio_num = ENC_A;
  pcnt_config.ctrl_gpio_num  = ENC_B;
  pcnt_config.channel        = PCNT_CHANNEL_0;
  pcnt_config.unit           = PCNT_UNIT_USED;
  pcnt_config.pos_mode       = PCNT_COUNT_INC;
  pcnt_config.neg_mode       = PCNT_COUNT_DEC;
  pcnt_config.lctrl_mode     = PCNT_MODE_REVERSE;
  pcnt_config.hctrl_mode     = PCNT_MODE_KEEP;
  pcnt_config.counter_h_lim  = 32767;
  pcnt_config.counter_l_lim  = -32768;

  pcnt_unit_config(&pcnt_config);
  pcnt_set_filter_value(PCNT_UNIT_USED, 100);
  pcnt_filter_enable(PCNT_UNIT_USED);
  pcnt_counter_pause(PCNT_UNIT_USED);
  pcnt_counter_clear(PCNT_UNIT_USED);
  pcnt_counter_resume(PCNT_UNIT_USED);
}

float getAngleM2() {
  int16_t count = 0;
  pcnt_get_counter_value(PCNT_UNIT_USED, &count);  
  return -360.0 * count / CPR;
}

void updateMotor2(float dt) {
  float theta = getAngleM2();
  m2_error = M2_theta_ref - theta;
  float derivative_raw = (m2_error - m2_error_prev) / dt;
  m2_derivative_filt = alpha * derivative_raw + (1 - alpha) * m2_derivative_filt;
  float control = M2_Kp * m2_error + M2_Kd * m2_derivative_filt;
  m2_error_prev = m2_error;

  float friction = 535;

  if (abs(m2_error) >= 1) {
    if (control > 0 && control < friction) control = friction;
    if (control < 0 && control > -friction) control = -510;
  }

  bool wantsMove = abs(m2_error) > 1;
  bool motorStopped = abs(m2_derivative_filt) < 0.5;

  if (wantsMove && motorStopped && !m2_kickActive) {
    m2_kickActive = true;
  }

  if (m2_kickActive) {
    if (abs(m2_derivative_filt) < 0.5) {
      if (control > 0) control = M2_PWM_START;
      else if (control < 0) control = -M2_PWM_START;
    } else {
      m2_kickActive = false;
    }
  }

  control = constrain(control, -680, 680);
  int pwm = abs(control);

  if (control > 0) {
    ledcWrite(M2_IN1, 0);
    ledcWrite(M2_IN2, pwm);
  } else {
    ledcWrite(M2_IN1, pwm);
    ledcWrite(M2_IN2, 0);
  }

  Serial.print("|| M2 | Ref: "); Serial.print(M2_theta_ref);
  //Serial.print(" Th:"); Serial.print(theta);
  if (!USE_SERIAL_SETPOINTS) { Serial.print(" , Gripper: "); Serial.println(setpoints.gripper);}
  else {Serial.print(" , Gripper: "); Serial.println(serialGripper);}
}

/*======================================================================
  LECTURA SERIAL
======================================================================*/
void readSerialSetpoints() {
  if (Serial.available()) {
    String data = Serial.readStringUntil('\n');
    int comma1 = data.indexOf(','); 
    int comma2 = data.indexOf(',', comma1 + 1);

    if (comma1 > 0 && comma2 > 0) { 
      serialTheta1  = data.substring(0, comma1).toFloat(); 
      serialTheta2  = data.substring(comma1 + 1, comma2).toFloat(); 
      serialGripper = data.substring(comma2 + 1).toInt(); 

      updateGripper(serialGripper);

      Serial.print("[SERIAL] Nuevo Setpoint -> "); 
      Serial.print(serialTheta1); Serial.print(" , "); 
      Serial.print(serialTheta2); Serial.print(" , Gripper: "); 
      Serial.println(serialGripper); 
    }
  }
}

/*======================================================================
  TIEMPO Y SETUP
======================================================================*/
const float dt = 0.005; // 200 Hz
unsigned long lastControlTime = 0;

void setup() {
  Serial.begin(115200);

  // 1. Gripper
  gripperServo.setPeriodHertz(50);
  gripperServo.attach(GRIPPER_PIN, 500, 2500); 
  gripperServo.write(GRIPPER_OPEN_ANGLE); // Posición inicial abierto

  // 2. ESP-NOW
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error al inicializar ESP-NOW");
    return;
  }
  esp_now_register_recv_cb(OnDataRecv);

  // 3. Encoders (PCNT)
  pinMode(ENC1_A, INPUT);
  pinMode(ENC1_B, INPUT);
  setupPCNT1();

  pinMode(ENC_A, INPUT);
  pinMode(ENC_B, INPUT);
  setupPCNT();

  // 4. Drivers Motores (PWM / LEDC)
  pinMode(M1_IN1, OUTPUT);
  pinMode(M1_IN2, OUTPUT);
  ledcAttach(M1_IN1, 3000, 10);
  ledcAttach(M1_IN2, 3000, 10);

  pinMode(M2_IN1, OUTPUT);
  pinMode(M2_IN2, OUTPUT);
  ledcAttach(M2_IN1, 20000, 10);
  ledcAttach(M2_IN2, 20000, 10);

  lastControlTime = micros();
  Serial.println("Sistema Unificado Dual Motor + Gripper Listo (@200Hz)");
}

/*======================================================================
  LOOP PRINCIPAL
======================================================================*/
void loop() {
  unsigned long now = micros();

  // Actualización de Referencias
  if (USE_SERIAL_SETPOINTS) {
    readSerialSetpoints();
    M1_theta_ref = serialTheta1;
    M2_theta_ref = serialTheta2;
  } else {
    M1_theta_ref = setpoints.theta1;
    M2_theta_ref = setpoints.theta2;
  }

  // Máquina de Estados del Robot
  switch (robotState) {

    case CHECK_HOME:
      if (limitM1Active) {
        Serial.println("HOME detectado");
        robotState = SET_ZERO;
      } else {
        Serial.println("Buscando HOME");
        robotState = SEARCH_HOME;
      }
      break;

    case SEARCH_HOME:
      robotState = SET_ZERO;
      break;

    case SET_ZERO:
      Serial.println("Motores referenciados a cero");
      ledcWrite(M1_IN1, 0); ledcWrite(M1_IN2, 0);
      ledcWrite(M2_IN1, 0); ledcWrite(M2_IN2, 0);

      m1_error = 0; m1_error_prev = 0; m1_derivative_filt = 0; m1_kickActive = false;
      m2_error = 0; m2_error_prev = 0; m2_derivative_filt = 0; m2_kickActive = false;

      pcnt_counter_clear(PCNT1_UNIT_USED);
      pcnt_counter_clear(PCNT_UNIT_USED);

      m1_homed = true;
      robotState = CONTROL;
      break;

    case CONTROL:
      // Loop cerrado estricto de control PD a 200 Hz (5000 µs)
      if (now - lastControlTime >= 5000) {
        lastControlTime += 5000;

        updateMotor1(dt);
        updateMotor2(dt);
      }
      break;

    case ERROR_STATE:
      ledcWrite(M1_IN1, 0); ledcWrite(M1_IN2, 0);
      ledcWrite(M2_IN1, 0); ledcWrite(M2_IN2, 0);
      break;
  }
}