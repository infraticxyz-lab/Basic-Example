# Infratic-example
# Infratic Example: ESP32 DHT11 Sensor to Solana Blockchain

**This is a basic example project demonstrating how to use the [Infratic C++ Library](https://github.com/infraticxyz-lab/Infratic-lib) to send data from a microcontroller directly to the blockchain.**

This specific example uses an **ESP32** and **DHT11 Sensor** to send **temperature and humidity data directly to the Solana blockchain**.

## 📦 What This Example Does

- Reads temperature and humidity using DHT11.
- Signs and sends on-chain transactions using the Infratic library.
- Stores data on Solana using an Anchor-compatible smart contract (example contract not included here, this focuses on the device side).

## 🛠️ Wiring Diagram

Refer to the following schematic to connect your DHT11 sensor to your ESP32:

![Wiring Diagram](image.png)

## 🚀 How to Run

1.  Update `ssid`, `password`, and Solana keys in `main.cpp`.
2.  Ensure you have the Infratic C++ library correctly included in your project.
3.  Flash the code to your ESP32.
4.  Open Serial Monitor to watch transactions being prepared and sent.
5.  Verify successful transactions on [Solana Explorer](https://explorer.solana.com?cluster=devnet).

---

Happy Building! 🚀