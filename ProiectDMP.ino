#include "pitches.h"
#include <Wire.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <Servo.h>

#define REST 0

volatile bool isHibernating = false;
const int ledPin = 7;
const int led2Pin = 6;
const int buzzer = 8;
const int trigPin = 11;  //sonar sensor leds
const int echoPin = 12;
const int buttonPin = 2;
volatile bool buttonPressed = false;
volatile int puls = 0;  //pwm signals
int step = 10;
volatile int countSeconds = 0;
int distanceThreshold = 10;  //in cm, can be changed in serial
int thisNote = 0;
Servo srvL;  //servo declaration
Servo srvR;

//serial commands
String inputString = ""; //holds the serial data
bool stringComplete = false; //true when enter was received


int melody[] = { REST, REST, REST, NOTE_DS4,
                 NOTE_E4, REST, NOTE_FS4, NOTE_G4, REST, NOTE_DS4,
                 NOTE_E4, NOTE_FS4, NOTE_G4, NOTE_C5, NOTE_B4, NOTE_E4, NOTE_G4, NOTE_B4,
                 NOTE_AS4, NOTE_A4, NOTE_G4, NOTE_E4, NOTE_D4,
                 NOTE_E4, REST, REST, NOTE_DS4 };

//note durations: 4 = quarter note, 8 = eighth note
int noteDurations[] = {
  2,
  4,
  8,
  8,
  4,
  8,
  8,
  4,
  8,
  8,
  8,
  8,
  8,
  8,
  8,
  8,
  8,
  8,
  2,
  16,
  16,
  16,
  16,
  2,
  4,
  8,
  4,
};

void setup() {
  // serial setup
  Serial.begin(9600);
  inputString.reserve(50);

  //sonar sensor setup
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);

  //ledPin(s) setup
  pinMode(ledPin, OUTPUT);
  pinMode(led2Pin, OUTPUT);

  //buzzer pin setup
  pinMode(buzzer, OUTPUT);

  //button setup - for external interrupts !!!
  pinMode(buttonPin, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(buttonPin), buttonInterrupt, FALLING);

  //servo setup
  srvL.attach(9);
  srvR.attach(10);

  //timer 0 initialization (not timer one because of the servos overlapping)
  cli();  // disable the global interrupts system
  OCR0A = 128;
  TIMSK0 |= (1 << OCIE0A);  //enable the Output Compare interrupt
  sei();

  neutralState();
}

void loop() {

  if (buttonPressed) {
    buttonPressed = false;
    isHibernating = true;
    digitalWrite(ledPin, LOW);
    digitalWrite(led2Pin, HIGH);
    noTone(buzzer);
    Serial.println("Button: pressed, entering hibernation");
  }

  checkSerial();

  if (isObjectClose()) {
    while (isObjectClose()) {
      alarmState();
      checkSerial();
    }
    noTone(buzzer);
    playWithServoR(90);
    playWithServoL(90);
    neutralState();
  } else if (!isHibernating)
    playTune();
  else if (isHibernating)
    digitalWrite(led2Pin, HIGH);
}

//called when new threshold is set
void serialEvent() {
  while (Serial.available() && !stringComplete) {
    char inChar = (char)Serial.read();
    if (inChar == '\n') {
      stringComplete = true;
    } else if (inChar != '\r') {
      inputString += inChar;
    }
  }
}

//executes command
void checkSerial() {
  serialEvent();
  if (!stringComplete) 
    return;
  if (inputString.startsWith("dist ")) 
  {
    int value = inputString.substring(5).toInt();
    if (value >= 2 && value <= 200) 
    {
      distanceThreshold = value;
      Serial.print("New threshold (cm): ");
      Serial.println(distanceThreshold);
    }
  }

  //reset string & flag
  inputString = "";
  stringComplete = false;
}

void playWithServoL(int angle) {
  srvL.write(angle);
}

void playWithServoR(int angle) {
  srvR.write(angle);
}

void playTune() {
  int noteDuration = 1000 / noteDurations[thisNote];
  if (melody[thisNote] != REST) {
    tone(buzzer, melody[thisNote], noteDuration);
  }

  unsigned long start = millis();
  while (millis() - start < noteDuration * 1.30) {
    checkSerial();
    if (isObjectClose()) {
      noTone(buzzer);
      return;  // loop() starts the alarm
    }
  }
  noTone(buzzer);
  thisNote = (thisNote + 1) % 27;
}

bool isObjectClose()  //fires a ping
{
  delay(30);  // let old echoes fade
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);

  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long duration = pulseIn(echoPin, HIGH);
  int distance = duration * 0.034 / 2;
  return distance > 0 && distance < distanceThreshold;
}

ISR(TIMER0_COMPA_vect)  //every milisecond ROUGHLY
{
  puls++;
  if (puls >= 977) {
    puls = 0;
    countSeconds++;
    if (countSeconds == 15) {
      isHibernating = true;
      digitalWrite(ledPin, 0);
    }
  }
}
void buttonInterrupt() {
  buttonPressed = true;
}

void blinkFast() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(ledPin, 1);
    delay(40);
    digitalWrite(ledPin, 0);
    delay(40);
  }
}

void alarmState() {
  digitalWrite(led2Pin, LOW);
  tone(buzzer, 2000);
  playWithServoR(30);
  playWithServoL(150);
  blinkFast();
  delay(150);  //time for servos to finish moving
  playWithServoR(150);
  playWithServoL(30);
  blinkFast();
  delay(150);
}

void neutralState() {
  cli();  //turn timer off tp reset variables
  isHibernating = false;
  digitalWrite(ledPin, HIGH);
  digitalWrite(led2Pin, LOW);
  countSeconds = 0;
  puls = 0;  //start a full second again
  sei();     //turn it back on
}
