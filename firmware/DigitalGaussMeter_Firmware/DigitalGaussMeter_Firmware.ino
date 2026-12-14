#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <cfloat> // Added to use FLT_MAX and FLT_MIN

// ===== OLED Display Configuration =====
// OLED display dimensions
#define SCREEN_WIDTH 128 // OLED display width, in pixels
#define SCREEN_HEIGHT 32 // OLED display height, in pixels

// Declaration for SSD1306 display connected to I2C (SDA, SCL pins)
#define OLED_RESET     -1 // Reset pin # (or -1 if sharing Arduino reset pin)
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// ===== ADS1115 ADC Configuration =====
// Initialize the ADS1115 ADC at default address (0x48)
Adafruit_ADS1115 ads;

// ===== LED Configuration =====
const int ledPin = 19; // IO19 for LED (Ensure your board supports this pin)

// ===== Calibration Parameters =====
// AH49H Hall Sensor Specifications
float V_zero = 1.713625;        // Voltage at zero magnetic field (V) - will be set dynamically
const float V_max = 2.4;               // Maximum voltage corresponding to +3000 Gauss (V)
const float V_min = 1.0;               // Minimum voltage corresponding to -3000 Gauss (V)
const float Gauss_max = 3000.0;        // Maximum Gauss
const float Gauss_min = -3000.0;       // Minimum Gauss

// Conversion Factor (Gauss per Volt)
const float slope = (Gauss_max - Gauss_min) / (V_max - V_min); // 6000 / 1.4 ≈ 4285.71 G/V

// Voltage Threshold for LED Control
const float threshold = 0.005;         // Voltage threshold for detecting magnetic field (V)

// Hysteresis thresholds to prevent rapid toggling
float upperThreshold = V_zero + threshold;                // e.g., 1.718625 V
float lowerThreshold = V_zero - threshold;                // e.g., 1.708625 V
float upperResetThreshold = V_zero + (threshold - 0.0025); // e.g., 1.716125 V
float lowerResetThreshold = V_zero - (threshold - 0.0025); // e.g., 1.711125 V

bool shouldLEDBeOn = false; // Flag to control LED state
bool isError = false;       // Flag to indicate error state

// ===== OLED Bitmap Configuration =====
// Your custom bitmap for the magnet
static const unsigned char PROGMEM image_magnet_2_bits[] = {
  0x00,0x00,0x00,0x00,0x00,0x10,0x00,0x00,0x00,0x38,0x00,0x00,
  0x00,0x4c,0x00,0x00,0x00,0x86,0x00,0x00,0x01,0xc4,0x00,0x00,
  0x03,0xe8,0x00,0x00,0x07,0xf0,0x00,0x00,0x0f,0xe0,0x00,0x00,
  0x1f,0xc0,0x00,0x00,0x3f,0x80,0x08,0x00,0x3f,0x00,0x1c,0x00,
  0x7e,0x00,0x26,0x00,0x7e,0x00,0x43,0x00,0x7c,0x00,0xe2,0x00,
  0x7c,0x01,0xf4,0x00,0x7e,0x03,0xf8,0x00,0x7e,0x07,0xf0,0x00,
  0x3f,0x9f,0xe0,0x00,0x3f,0xff,0xc0,0x00,0x1f,0xff,0x80,0x00,
  0x0f,0xff,0x00,0x00,0x07,0xfe,0x00,0x00,0x01,0xf8,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00
};

// ===== Setup Function =====
void setup(void) {
  // Initialize Serial Monitor for debugging
  Serial.begin(9600);
  while (!Serial) {
    ; // Wait for Serial to initialize (necessary for some boards)
  }

  Serial.println("Initializing ADS1115 and OLED...");

  // Initialize OLED display
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { // Address 0x3C for most SSD1306
    Serial.println(F("SSD1306 allocation failed. Check connections."));
    while (1); // Halt if OLED initialization fails
  }
  Serial.println("OLED initialized successfully.");

  // Clear the buffer
  display.clearDisplay();

  // Initialize ADS1115
  Serial.println("Attempting to initialize ADS1115...");
  if (!ads.begin()) {
    Serial.println("Failed to initialize ADS1115. Check connections.");
    displayErrorOnOLED("ADS1115 Init Failed");
    while (1); // Halt if ADS1115 initialization fails
  }
  Serial.println("ADS1115 initialized successfully.");

  // Set gain (±4.096V range) to cover typical Hall sensor output
  ads.setGain(GAIN_ONE); // 1 bit = 0.125 mV (±4.096V)
  Serial.println("ADS1115 gain set to GAIN_ONE (±4.096V).");

  // Initialize LED Pin
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, LOW); // Ensure LED is initially OFF

  // Initialize OLED Static Elements
  initializeOLED();

  // Perform Boot-Time Voltage Stability Check
  if (!performVoltageStabilityCheck()) {
    // If supply is unstable after 5 attempts, display error and halt
    displayErrorOnOLED("Supply Unstable");
    Serial.println("Supply is unstable. Please reset the controller.");
    while (1); // Halt further operations
  }

  Serial.println("Setup complete.\n");
}

// ===== Function to Initialize OLED Static Elements =====
void initializeOLED() {
  // Clear display buffer
  display.clearDisplay();

  // Draw Magnet Bitmap
  display.drawBitmap(6, 4, image_magnet_2_bits, 25, 25, 1);

  // Draw Rectangle Border
  display.drawRect(2, 2, 124, 28, 1);

  // Set Text Properties
  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);

  // Display Static Labels
  display.setCursor(37, 7);
  display.print("Volts:");

  display.setCursor(37, 18);
  display.print("Gauss:");

  // Push the buffer to the display
  display.display();
}

// ===== Function to Perform Boot-Time Voltage Stability Check =====
bool performVoltageStabilityCheck() {
  const int maxAttempts = 5;
  const int readingsPerAttempt = 10;
  const unsigned long intervalBetweenReadings = 100; // in milliseconds
  const float stabilityThreshold = 0.001; // Voltage variation threshold (V)

  for (int attempt = 1; attempt <= maxAttempts; attempt++) {
    Serial.print("Voltage Stability Check - Attempt ");
    Serial.println(attempt);

    float readings[readingsPerAttempt];
    float sum = 0.0;
    float minV = FLT_MAX;
    float maxV = FLT_MIN;

    // Collect readings over 1 second
    for (int i = 0; i < readingsPerAttempt; i++) {
      int16_t adc = ads.readADC_SingleEnded(0);
      float voltage = adc * 0.125 / 1000.0; // Convert mV to V
      readings[i] = voltage;
      sum += voltage;

      if (voltage < minV) minV = voltage;
      if (voltage > maxV) maxV = voltage;

      delay(intervalBetweenReadings);
    }

    float avgVoltage = sum / readingsPerAttempt;
    float variation = maxV - minV;

    Serial.print("Average Voltage: ");
    Serial.print(avgVoltage, 5);
    Serial.print(" V | Variation: ");
    Serial.print(variation, 5);
    Serial.println(" V");

    if (variation < stabilityThreshold) {
      V_zero = avgVoltage; // Set dynamic reference voltage
      Serial.print("Voltage stable. Setting V_zero to ");
      Serial.print(V_zero, 5);
      Serial.println(" V");

      // Update hysteresis thresholds based on new V_zero
      updateHysteresisThresholds();

      return true; // Stable voltage found
    } else {
      Serial.println("Voltage unstable.");
    }
  }

  // After maxAttempts, voltage is still unstable
  return false;
}

// ===== Function to Update Hysteresis Thresholds =====
void updateHysteresisThresholds() {
  // Recalculate thresholds based on new V_zero
  upperThreshold = V_zero + threshold;                // e.g., 1.718625 V
  lowerThreshold = V_zero - threshold;                // e.g., 1.708625 V
  upperResetThreshold = V_zero + (threshold - 0.0025); // e.g., 1.716125 V
  lowerResetThreshold = V_zero - (threshold - 0.0025); // e.g., 1.711125 V

  Serial.print("Updated Thresholds:\n");
  Serial.print("Upper Threshold: ");
  Serial.print(upperThreshold, 5);
  Serial.println(" V");
  Serial.print("Lower Threshold: ");
  Serial.print(lowerThreshold, 5);
  Serial.println(" V");
  Serial.print("Upper Reset Threshold: ");
  Serial.print(upperResetThreshold, 5);
  Serial.println(" V");
  Serial.print("Lower Reset Threshold: ");
  Serial.print(lowerResetThreshold, 5);
  Serial.println(" V\n");
}

// ===== Loop Function =====
void loop(void) {
  // ===== Read and Display Voltage and Gauss =====
  readAndDisplay();
}

// ===== Function to Read ADC, Convert to Gauss, and Display =====
void readAndDisplay() {
  // Read three ADC samples for averaging
  int16_t adc0_1 = ads.readADC_SingleEnded(0);
  delay(10); // Short delay between samples
  int16_t adc0_2 = ads.readADC_SingleEnded(0);
  delay(10); // Short delay between samples
  int16_t adc0_3 = ads.readADC_SingleEnded(0);

  // Calculate average ADC value
  float adc0_avg = (adc0_1 + adc0_2 + adc0_3) / 3.0;

  // Convert average ADC reading to voltage
  float voltage = adc0_avg * 0.125 / 1000.0; // Convert mV to V

  // Convert voltage to Gauss
  float gauss = (voltage - V_zero) * slope;

  // Print the results to the Serial Monitor
  Serial.print("ADC0 Avg: ");
  Serial.print(adc0_avg);
  Serial.print(" | Voltage: ");
  Serial.print(voltage, 5); // 5 digits including decimal
  Serial.print(" V | Magnetic Field: ");
  Serial.print(gauss, 1); // 2 decimal places
  Serial.println(" G");

  // Determine if voltage crosses thresholds
  if (!isError) { // Only process if not in error state
    if (voltage > V_max || voltage < V_min) {
      isError = true;
      Serial.println("Error: Voltage out of range! Measurement is inaccurate.");
      displayErrorOnOLED("Voltage Out of Range!");
      // Turn OFF LED in error state
      digitalWrite(ledPin, LOW);
    }
    else {
      if (voltage > upperThreshold || voltage < lowerThreshold) {
        shouldLEDBeOn = true;
      }
      else if (voltage <= upperResetThreshold && voltage >= lowerResetThreshold) {
        shouldLEDBeOn = false;
      }
    }
  }

  // Control LED based on shouldLEDBeOn flag
  if (!isError) {
    if (shouldLEDBeOn) {
      digitalWrite(ledPin, HIGH); // Turn LED ON
    }
    else {
      digitalWrite(ledPin, LOW);  // Turn LED OFF
    }
  }

  // Display voltage and Gauss on OLED
  if (!isError) {
    displayDynamicData(voltage, gauss);
  }
}

// ===== Function to Display Dynamic Data on OLED =====
void displayDynamicData(float voltage, float gauss) {
  Serial.println("Updating OLED Display...");

  // Set text properties for dynamic data
  display.setTextSize(1);              // Text size (1-8)
  display.setTextColor(SSD1306_WHITE); // Text color

  // Clear and update Voltage
  // Define the area to clear (width depends on maximum characters)
  // Assuming 6 characters for voltage: "1.7136"
  display.fillRect(76, 7, 40, 8, SSD1306_BLACK); // Clear the Voltage area
  display.setCursor(76, 7); // Position next to "Volts:"
  display.print(voltage, 4); // 4 decimal places

  // Clear and update Gauss
  // Assuming 6 characters for gauss: "3000.00"
  display.fillRect(76, 18, 40, 8, SSD1306_BLACK); // Clear the Gauss area
  display.setCursor(76, 18); // Position next to "Gauss:"
  display.print(gauss, 1); // 1 decimal places

  // Special case: If voltage is exactly V_zero, display - G
  if (fabs(voltage - V_zero) < 0.0001) { // Adjust the tolerance as needed
    display.setCursor(76, 18);
    display.print("-");
  }

  // Push the buffer to the display
  display.display();
  Serial.println("Voltage and Gauss displayed on OLED.\n");
}

// ===== Function to Display Error on OLED =====
void displayErrorOnOLED(const char* errorMsg) {
  display.clearDisplay(); // Clear the buffer

  // Draw Magnet Bitmap
  display.drawBitmap(6, 4, image_magnet_2_bits, 25, 25, 1);

  // Draw Rectangle Border
  display.drawRect(2, 2, 124, 28, 1);

  // Set text properties for Error
  display.setTextSize(1);              // Text size (1-8)
  display.setTextColor(SSD1306_WHITE); // Text color
  display.setCursor(37, 12);           // Centered error message

  // Display the error message
  display.println("ERROR:");
  display.println(errorMsg);

  // Push the buffer to the display
  display.display();
}
