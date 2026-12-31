# Smart IoT-Based Dynamic Fire Evacuation and Safe Route Guidance System

## 1. Project Overview

The **Smart IoT-Based Dynamic Fire Evacuation and Safe Route Guidance System** is an IoT-based solution designed to improve fire monitoring and evacuation guidance in buildings.

The system monitors smoke, temperature, humidity, and motion conditions across a simulated building. When a fire is detected, the system identifies hazardous locations, calculates safe evacuation routes, and guides occupants using corridor LEDs. It also provides real-time monitoring, alerts, and historical sensor data.

The project uses an ESP32 simulated in Wokwi, MQTT communication through the EMQX broker, Node-RED for central processing and route calculation, a Node-RED Dashboard for live monitoring, and ThingSpeak for historical data visualization.

## 2. Problem and Motivation

During a building fire, occupants may have difficulty identifying safe evacuation routes. Fixed evacuation signs may not reflect changing hazards or blocked routes.

This project addresses this problem by monitoring building conditions and dynamically calculating evacuation routes that avoid locations identified as hazardous.

The main objectives are to:

- Detect smoke and abnormal temperature conditions.
- Monitor the status of rooms and corridors.
- Identify missing sensor updates and connection failures.
- Calculate safe evacuation routes.
- Guide occupants through corridor LEDs.
- Display live system information and alerts.
- Store sensor readings for historical review.

## 3. Building Model

The simulated building contains:

- **4 rooms:** Room_A, Room_B, Room_C, and Room_D.
- **6 corridors:** Corridor_1 to Corridor_6.
- **2 exits:** Exit_1 and Exit_2.

Smoke and temperature monitoring is implemented across the rooms and corridors. PIR motion sensors are installed in rooms only. Corridor LEDs provide visual evacuation guidance.

## 4. System Architecture and Data Flow

The system is organized into the following layers:

1. **Sensing and Actuation Layer:** MQ-2 smoke sensors, DHT22 temperature and humidity sensors, PIR motion sensors, corridor LEDs, and a buzzer.
2. **Device and Local Processing Layer:** The ESP32 reads sensor values, performs local fire detection, activates the buzzer, and controls the corridor LEDs when it receives commands.
3. **Connectivity Layer:** Wi-Fi and MQTT provide communication between the ESP32, EMQX, and Node-RED.
4. **Processing Layer:** Node-RED validates telemetry, maintains location states, detects hazards and connection failures, calculates evacuation routes, and generates corridor LED commands.
5. **Application and Cloud Layer:** The Node-RED Dashboard displays live system information, while ThingSpeak stores and visualizes historical temperature and smoke readings.

### Telemetry Flow

1. Sensors provide readings to the ESP32.
2. The ESP32 performs local processing and publishes location telemetry using MQTT.
3. The EMQX broker forwards telemetry to Node-RED.
4. Node-RED processes the incoming data and updates the system state.
5. The Dashboard displays current information.
6. Node-RED periodically sends selected readings to ThingSpeak for historical storage and charts.

### Control Flow

1. Node-RED calculates safe evacuation routes and determines the required corridor LED states.
2. Node-RED publishes control commands through EMQX using MQTT.
3. The ESP32 receives the commands and controls the corridor LEDs.

The ESP32 also activates the buzzer locally when its fire-detection condition is met.

## 5. Hardware Components

| Component | Purpose |
|---|---|
| ESP32 DevKit | Main microcontroller for sensor acquisition, local processing, and communication |
| MQ-2 Smoke Sensors | Detect smoke conditions |
| DHT22 Sensors | Measure temperature and humidity |
| PIR Motion Sensors | Detect motion in rooms |
| MCP23017 I/O Expander | Expands the available digital input/output pins |
| Corridor LEDs | Indicate evacuation guidance |
| Buzzer | Provides a local audible fire alert |

The project is implemented as a simulation. No physical hardware prototype is included in the current implementation.

## 6. Software and Technologies

| Technology | Purpose |
|---|---|
| Wokwi | ESP32 and sensor simulation |
| Arduino C++ | ESP32 firmware |
| Wi-Fi | Network connectivity |
| MQTT | Telemetry and control messaging |
| EMQX | MQTT message broker |
| Node-RED | Telemetry processing, hazard and fault logic, route calculation, and ThingSpeak integration |
| Node-RED Dashboard | Live monitoring and visualization |
| ThingSpeak | Historical sensor data storage and charts |

## 7. Fire Detection and Local Processing

The ESP32 detects a local fire condition when either of the following conditions is met:

- The MQ-2 smoke sensor indicates smoke detection.
- At least two valid high-temperature readings meet or exceed **50°C**.

The high-temperature counter is reset when a valid temperature reading falls below the threshold. Invalid temperature readings do not increment or reset the counter.

In the Wokwi simulation, the smoke level is increased to trigger the MQ-2 digital output. The firmware interprets a **LOW digital output** as smoke detected.

When a fire is detected in any monitored location, the ESP32 activates the buzzer. Centralized hazard processing and evacuation route calculation are performed by Node-RED.

PIR sensors detect motion in rooms; they do not count people or provide continuous person tracking.

## 8. MQTT Communication

The ESP32 and Node-RED communicate through the public EMQX MQTT broker.

### Broker Configuration

- **Broker:** `broker.emqx.io`
- **Port:** `1883`
- **Protocol:** MQTT

### MQTT Topics

| Topic | Direction | Purpose |
|---|---|---|
| `fire-evacuation/smart-evacuation-system/telemetry` | ESP32 → Node-RED | Sends sensor readings and location information |
| `fire-evacuation/smart-evacuation-system/commands/exits` | Node-RED → ESP32 | Sends corridor LED control commands |

Telemetry messages identify the reporting location using `locationId` and include the available sensor readings and device information. Presence information is applicable to rooms; it is not provided for corridors.

## 9. Node-RED Processing and Dashboard

Node-RED is responsible for the system's central processing and coordination. Its responsibilities include:

- Receiving and validating sensor telemetry.
- Maintaining the latest state of monitored locations.
- Monitoring incoming data and identifying locations that stop reporting.
- Detecting hazardous locations based on the configured system logic.
- Calculating safe evacuation routes using the building connectivity.
- Generating and publishing corridor LED commands.
- Forwarding selected sensor readings to ThingSpeak.

The Node-RED Dashboard includes the following monitoring areas:

- **Building Map:** Shows the building layout and evacuation guidance.
- **Live Status:** Displays the latest status of monitored locations.
- **Evacuation Routes:** Displays calculated safe paths.
- **Alerts and Maintenance:** Displays fire-related alerts and connection or maintenance warnings.

## 10. ThingSpeak Integration

ThingSpeak is used to store the history of temperature and smoke readings for rooms and corridors and to display these readings as charts.

Fire detection and evacuation route calculation are performed by **Node-RED**, not by ThingSpeak.

### ThingSpeak Channels

| Channel | Stored Data | Channel Link |
|---|---|---|
| Room Channel | Temperature and smoke readings for the 4 rooms | [Open Room Channel](https://thingspeak.mathworks.com/channels/3632714) |
| Corridors Temperature Channel | Temperature readings for the 6 corridors | [Open Corridors Temperature Channel](https://thingspeak.mathworks.com/channels/3632717) |
| Corridors Smoke Channel | Smoke readings for the 6 corridors | [Open Corridors Smoke Channel](https://thingspeak.mathworks.com/channels/3632720) |

Every **20 seconds**, Node-RED sends the latest readings to the three ThingSpeak channels using **HTTP GET** requests and the corresponding channel Write API Keys.

Smoke values are stored as:

- `1` — Smoke detected.
- `0` — Smoke not detected.

Locations that are offline are sent as empty values.

The historical data can be used to review an incident, including when a fire started, which locations were affected, and how temperature changed over time. It also helps verify test results and identify sensors that stop sending data.

**Security Note:** ThingSpeak Write API Keys are configured in Node-RED and must not be published in this public repository.

## 11. Setup and Reproduction Instructions

### 11.1 Open the Wokwi Simulation

1. Open the project using the following link:

   [Wokwi Fire Evacuation Simulation](https://wokwi.com/projects/484778845769304065)

2. Start the simulation.
3. Open the Serial Monitor to observe ESP32 connection messages and output.

### 11.2 Configure and Run Node-RED

1. Install Node.js and Node-RED.
2. Start Node-RED and open the editor.
3. Import `node-red/flows.json` from this repository.
4. Check the MQTT broker configuration and ensure it uses `broker.emqx.io` on port `1883`.
5. Configure the ThingSpeak nodes with the Write API Keys for the three channels.
6. Deploy the flow.
7. Open the configured Node-RED Dashboard and check that incoming data and system status are displayed.

### 11.3 Run the End-to-End Demonstration

1. Start the Wokwi simulation.
2. Confirm that the ESP32 connects to Wi-Fi and the MQTT broker.
3. Confirm that Node-RED receives telemetry.
4. Change simulated sensor conditions in Wokwi.
5. Observe the resulting status, alerts, evacuation routes, and corridor LED commands in Node-RED and the Dashboard.
6. Check ThingSpeak to confirm that readings are updated and historical data is recorded.

## 12. Testing Scenarios

The system was validated using normal operation, hazard conditions, evacuation behavior, and failure conditions.

| Scenario | Input or Condition | Expected Behavior |
|---|---|---|
| Normal Operation | Normal smoke and temperature readings | Locations remain in normal status and no fire alert is generated. |
| Smoke Detection | MQ-2 indicates smoke | The ESP32 detects the local fire condition and activates the buzzer; Node-RED updates the hazard state. |
| High Temperature | At least two valid readings are at or above 50°C | The location is identified as hazardous. |
| Evacuation Routing | A fire is detected in a building location | Node-RED calculates a safe route that avoids hazardous locations and sends corridor LED commands. |
| Connection Failure | A location stops sending telemetry beyond the configured timeout | Node-RED generates a connection or maintenance alert. |
| Return to Normal | The hazard condition is cleared and normal readings are received | The system updates the location state according to the implemented processing logic. |

## 13. Limitations and Future Improvements

### Limitations

- The system is implemented and validated through simulation rather than a physical hardware prototype.
- The simulated building is limited to four rooms, six corridors, and two exits.
- The system depends on network connectivity and the availability of the public MQTT broker.

### Future Improvements

- Implement the system using physical hardware.
- Extend the solution to support larger and more complex buildings.

## 14. Team Contributions

### Amal Dweikat — Student ID: 12323876

- ESP32 firmware development.
- Sensor integration and local fire detection.
- MQTT communication between the ESP32 and EMQX.
- Buzzer and corridor LED control.
- Node-RED Dashboard design and visualization.

### Fawzia Issawi — Student ID: 12324291

- Node-RED flow development.
- Telemetry validation and location-state management.
- Fire and connection-failure monitoring.
- Safe evacuation route calculation.
- ThingSpeak integration.
- System testing and validation.

Both team members contributed to the system design, integration, and overall project development.

## 15. Project Resources

- **Wokwi Simulation:** [Open Wokwi Project](https://wokwi.com/projects/484778845769304065)
- **Room ThingSpeak Channel:** [Open Channel](https://thingspeak.mathworks.com/channels/3632714)
- **Corridors Temperature ThingSpeak Channel:** [Open Channel](https://thingspeak.mathworks.com/channels/3632717)
- **Corridors Smoke ThingSpeak Channel:** [Open Channel](https://thingspeak.mathworks.com/channels/3632720)

---

**Course:** Internet of Things (IoT)  
**Project:** Smart IoT-Based Dynamic Fire Evacuation and Safe Route Guidance System  
**Instructor:** Dr. Moamin Abughazala
