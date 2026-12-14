/* this code is used for programming an ESP32-S3 as an electronic instrument inspired by the hangdrum
 * Author: Eric Mersch
*/

// Include I2S driver
#include <driver/i2s.h>
#include <math.h>
#ifdef __AVR__
  #include <avr/power.h>
#endif

// Audio
// I2S Pin Definitions for ESP32-S3
#define I2S_NUM       I2S_NUM_0
#define I2S_BCK_IO    4 // bit clock
#define I2S_WS_IO     6 // Word select
#define I2S_DO_IO     5 // Data out

// Sample rate and wave parameters
const int SAMPLE_RATE = 8000; //samples per seconds
float amplitude = 600;    // Amplitude of the sine wave
float increase_rate = 0.05; //linear ramp up rate of increase
float decrease_rate = 0.9998; //exponentional ramp down factor
float lfo_frequency = 1.2; //frequency of the lfo (Hz)

// Key states
#define KEY_SILENT     0 // no sound
#define KEY_PRESSED  1 // key pressed
#define KEY_RELEASED 2 // release
#define NUM_KEY 9 //9 notes

int   keyPressed[NUM_KEY] = {0};
int   keyState[NUM_KEY] = {0};
float keyPhase[NUM_KEY] = {0};
float keyAmplitude[NUM_KEY] = {0};

// Key frequencies
float   keyFrequencies[128]={0};//{50,57,58,60,62,64,65,67,69}; //{100.0f,200.0f,300.0f,400.0f,500.0f,600.0f,800.0f,900.0f,700.0f};//{330.0f*0.5f,330.0f*1.0f,330.0f*1.20f,330.0f*1.3333333f,330.0f*1.5f,330.0f*1.6666666f,330.0f*2.0f,330.0f*2.0f*1.20f,330.0f*2.0f*1.33333333333f};

float phaseLFO[NUM_KEY] = {0};

int notes[] =  {50,58,62,65,69,67,64,60,57}; // hangdrum

// {52,57,60,69,72,76,71,65,64}; // kalimba

//{67,68,71,72,74,75,78,79,80};//tzigane

//{65,66,67,69,71,72,74,76,78};//court-long-long

//{54,57,58,61,62,64,67,68,71}; //{64,67,68,71,72,74,77,78,81};//truc remplissant

//{59,68,65,62,71,77,74,83,80};//tierces

//{67,68,71,72,74,75,78,79,80};//tzigane

//{67,72,76,77,79,84,88,89,91};//koshi chime terra



int threshold = 0;  // if 0 is used, benchmark value is used. Its by default 1,5% change, can be changed by touchSetDefaultThreshold(float percentage)

bool touch1detected = false;
bool touch2detected = false;
bool touch3detected = false;
bool touch4detected = false;
bool touch5detected = false;
bool touch6detected = false;
bool touch7detected = false;
bool touch8detected = false;
bool touch9detected = false;

void gotTouch1() {
  touch1detected = true;
}

void gotTouch2() {
  touch2detected = true;
}

void gotTouch3() {
  touch3detected = true;
}

void gotTouch4() {
  touch4detected = true;
}

void gotTouch5() {
  touch5detected = true;
}

void gotTouch6() {
  touch6detected = true;
}

void gotTouch7() {
  touch7detected = true;
}

void gotTouch8() {
  touch8detected = true;
}

void gotTouch9() {
  touch9detected = true;
}

void i2s_install() {

    // Built-in DACs are only supported on I2S_NUM_0 on classic ESP32
  i2s_config_t i2s_config = {
    .mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_DAC_BUILT_IN),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT, // Built-in DAC reads top 8 bits
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_MSB,
    .intr_alloc_flags = 0,
    .dma_buf_count = 8,
    .dma_buf_len = DMA_BUF_LEN,
    .use_apll = false,
    .tx_desc_auto_clear = true,
    .fixed_mclk = 0
  };

  i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  // Enable both DAC channels: GPIO 25 (RIGHT) and GPIO 26 (LEFT)
  i2s_set_dac_mode(I2S_DAC_CHANNEL_BOTH_EN);

  /*
  // Set up I2S Processor configuration for TX only
  const i2s_config_t i2s_config = {
    .mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_RIGHT,
    .communication_format = i2s_comm_format_t(I2S_COMM_FORMAT_STAND_I2S),
    .intr_alloc_flags = 0,
    .dma_buf_count = 8,
    .dma_buf_len = 64,
    .use_apll = false
  };

  i2s_driver_install(I2S_NUM, &i2s_config, 0, NULL);
  */
}

void i2s_setpin() {
  // Set I2S pin configuration for output (amp)
  const i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_BCK_IO,
    .ws_io_num = I2S_WS_IO,
    .data_out_num = I2S_DO_IO,
    .data_in_num = I2S_PIN_NO_CHANGE
  };

  i2s_set_pin(I2S_NUM, &pin_config);
}

void playNote(uint8_t keyIndex){
    if (keyState[keyIndex] == KEY_SILENT) {
        keyPhase[keyIndex] = 0;
    }
    keyState[keyIndex] = KEY_PRESSED;
}
  
  void releaseNote(uint8_t keyIndex){
  if (keyState[keyIndex] == KEY_PRESSED) {
        keyState[keyIndex] = KEY_RELEASED;
    }
 
  }


void generateWaveOutput() {
  // Generate wave and write it to I2S buffer
    int16_t buffer[64];
    for (int l = 0; l<64;l++){//for each sample
      float value = 0;//initiate to 0
    for (int i = 0; i < NUM_KEY; i++) {//for each note
        if (keyState[i] == KEY_SILENT) continue;

        // Add signal to output
        float frequency = keyFrequencies[notes[i]];
        float keyValue = sinf(keyPhase[i]);
        float lfo = cosf(phaseLFO[i]);

        if (keyState[i] == KEY_PRESSED) {
            if (keyAmplitude[i] < 1) {
                keyAmplitude[i] += increase_rate;
                keyValue *= keyAmplitude[i];
            }
            }

        // Update the amplitude if the key was released
        if (keyState[i] == KEY_RELEASED) {
            if (keyAmplitude[i] > 0.0001) {
                keyValue *= keyAmplitude[i];
                keyAmplitude[i] *= decrease_rate;
            } else {
                keyState[i] = KEY_SILENT;
                keyAmplitude[i] = 0;
                keyValue = 0;
                phaseLFO[i] = 0;
            }
        }

        // Add key to output
        value += keyValue * lfo * amplitude ;//atanf(keyValue * lfo * 2.8f) * 1.5708f * amplitude;

        // Update phase

        float phaseIncrement = (2.0f * PI * frequency) / SAMPLE_RATE;
        
        keyPhase[i] += phaseIncrement;
        if (keyPhase[i] >= 2.0f * PI) {
            keyPhase[i] -= 2.0f * PI;
        } 

        float phaseLFOIncrement = (2.0f * PI * lfo_frequency) / SAMPLE_RATE;
        
        phaseLFO[i] += phaseLFOIncrement;
        if (phaseLFO[i] >= 2.0f * PI) {
            phaseLFO[i] -= 2.0f * PI;
        }
        
    }
      

    buffer[l] = (int16_t)(value);
  
    }

  

  // Send the buffer to the I2S amplifier
  size_t bytesWritten;
  i2s_write(I2S_NUM, &buffer, sizeof(buffer), &bytesWritten, portMAX_DELAY);
}




void setup() {

  i2s_install();
  i2s_setpin();

  for(int i = 0;i<128;i++){
    keyFrequencies[i]=(440.0f*powf(2.0f,((i-69)/12.0f)));
    }


  //touchSetCycles(0x1000, 0x1000);

  touchSetDefaultThreshold(10);

  touchAttachInterrupt(T1, gotTouch1, threshold);
  touchAttachInterrupt(T2, gotTouch2, threshold);
  touchAttachInterrupt(T7, gotTouch3, threshold);
  touchAttachInterrupt(T8, gotTouch4, threshold);
  touchAttachInterrupt(T9, gotTouch5, threshold);
  touchAttachInterrupt(T10, gotTouch6, threshold);
  touchAttachInterrupt(T11, gotTouch7, threshold);
  touchAttachInterrupt(T12, gotTouch8, threshold);
  touchAttachInterrupt(T13, gotTouch9, threshold);
    
}



void loop(){
  if (touch1detected) {
    touch1detected = false;
    if (touchInterruptGetLastStatus(T1)) {
      playNote(0);
    } else {
      releaseNote(0);//48,55,60,62,67,69,72
    }
  }
  if (touch2detected) {
    touch2detected = false;
    if (touchInterruptGetLastStatus(T2)) {
      playNote(1);
    } else {
      releaseNote(1);
    }
  }

   if (touch3detected) {
    touch3detected = false;
    if (touchInterruptGetLastStatus(T7)) {
      playNote(2);
    } else {
      releaseNote(2);
    }
  }

     if (touch4detected) {
    touch4detected = false;
    if (touchInterruptGetLastStatus(T8)) {
      playNote(3);
    } else {
      releaseNote(3);
    }
  }

  if (touch5detected) {
    touch5detected = false;
    if (touchInterruptGetLastStatus(T9)) {
      playNote(4);
    } else {
      releaseNote(4);
    }
  }

    if (touch6detected) {
    touch6detected = false;
    if (touchInterruptGetLastStatus(T10)) {
      playNote(5);
    } else {
      releaseNote(5);
    }
  }

  if (touch7detected) {
    touch7detected = false;
    if (touchInterruptGetLastStatus(T11)) {
      playNote(6);
    } else {
      releaseNote(6);
    }
  }

  
  if (touch8detected) {
    touch8detected = false;
    if (touchInterruptGetLastStatus(T12)) {
      playNote(7);
    } else {
      releaseNote(7);
    }
  }

  
  if (touch9detected) {
    touch9detected = false;
    if (touchInterruptGetLastStatus(T13)) {
      playNote(8);
    } else {
      releaseNote(8);
    }
  }
  
  generateWaveOutput();
  
}
