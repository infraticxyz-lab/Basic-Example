# Infratic-example
# Infratic Example: x402 Escrow on ESP32

**This example shows how to use the [Infratic C++ Library](https://github.com/infraticxyz-lab/Infratic-lib) to run an x402 escrow flow on Solana directly from an ESP32.**

## 📦 What This Example Does

- Creates an escrow (buyer locks SOL for an order)
- Reads the escrow account from the chain
- Seller confirms delivery with a proof hash
- Buyer releases the payment to the seller
- Optional scenarios: cancel after expiration, dispute

The escrow program used on devnet: `3kk7vGfWwT7Uq7M6uV5cfSyXodbsr7Py6gmBYDCMvstQ`

## 🚀 How to Run

1. Copy `include/secrets.example.h` to `include/secrets.h` and fill in WiFi and devnet wallet keys. `secrets.h` is ignored by git.
2. Make sure buyer and seller wallets have devnet SOL.
3. Build and flash with PlatformIO. The project uses `../Infratic-lib` as the library (see `platformio.ini`).
4. Open Serial Monitor (115200) to watch the transactions.
5. Verify transactions on [Solana Explorer](https://explorer.solana.com?cluster=devnet).

---

Happy Building! 🚀
