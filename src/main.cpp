#include <TFT_eSPI.h>
#include <SPI.h>
#include <Arduino.h>
#include <DHT.h>
#include <WiFi.h>
#include "Infratic-lib.h"

String lastTxSignature;
bool initDone = false;
String derivedPDA = "";
uint8_t pdaBump = 0;

#define DHTPIN 21
#define DHTTYPE DHT11

const char* ssid     = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";
const String PRIVATE_KEY_BASE58 = "PRIVATE_KEY_BASE58";
const String PUBLIC_KEY_BASE58 = "PUBLIC_KEY_BASE58";
// const String PUBLIC_KEY_BASE58 = "U2Ap2uLGYVPR6MLmwCoo3jLEZJC4ktNjoPxBcCKJAvo";
const String ProgramIdBase58 = "7GgVT6MYfd1q9oBrQH9pPCoLFaBZDNX7TK1Bm74nmEd5";

const String solanaRpcUrl = "https://api.devnet.solana.com";

Infratic solana(solanaRpcUrl);
DHT dht(DHTPIN, DHTTYPE);

bool deriveTempDataPDA(String& outPDA, uint8_t& outBump) {
    Serial.println("\n Deriving PDA");
    
    std::vector<uint8_t> authBytes = base58ToPubkey(PUBLIC_KEY_BASE58);
    std::vector<std::vector<uint8_t>> seeds = {
        {'t','e','m','p','_','d','a','t','a'},
        authBytes
    };
    
    if (solana.derivePDA(seeds, ProgramIdBase58, outPDA, outBump)) {
        Serial.println("✅ PDA: " + outPDA);
        Serial.printf("   Bump: %d\n", outBump);
        return true;
    }
    
    Serial.println("❌ PDA derivation failed");
    return false;
}

void sendAnchorInstructionWithPDA(
    const std::string& functionName,
    const std::vector<uint8_t>& payload
) {

    uint8_t privateKey[128];
    size_t privLen = sizeof(privateKey);
    if (!base58Decode(PRIVATE_KEY_BASE58, privateKey, privLen) || privLen < 64) {
        Serial.println("❌ Private key decode failed");
        return;
    }

    Pubkey authority = Pubkey::fromBase58(PUBLIC_KEY_BASE58);
    Keypair signer = Keypair::fromPrivateKey(privateKey);
    
    std::vector<uint8_t> programId = base58ToPubkey(ProgramIdBase58);
    Pubkey pda = Pubkey::fromBase58(derivedPDA);

    std::vector<uint8_t> discriminator = solana.calculateDiscriminator(functionName);
    std::vector<uint8_t> data = discriminator;
    data.insert(data.end(), payload.begin(), payload.end());

    Instruction ix(
        Pubkey{programId},
        functionName == "initialize" ? std::vector<AccountMeta>{
            AccountMeta::writable(pda, false),
            AccountMeta::writable(authority, true),
            AccountMeta{Pubkey::fromBase58("11111111111111111111111111111111"), false, false}
        } : std::vector<AccountMeta>{
            AccountMeta::writable(pda, false),
            AccountMeta::signer(authority)
        },
        data
    );

    Transaction tx;
    tx.fee_payer = authority;
    tx.recent_blockhash = solana.getLatestBlockhash();
    
    if (tx.recent_blockhash.isEmpty()) {
        Serial.println("❌ Failed to get blockhash!");
        return;
    }
    
    Serial.println("✓ Blockhash: " + tx.recent_blockhash);
    
    tx.add(ix);
    tx.sign({signer});
    
    String txBase64 = tx.serializeBase64();
    Serial.printf("✓ Transaction serialized: %d bytes\n", txBase64.length());

    String txSig;
    if (solana.sendRawTransaction(txBase64, txSig)) {
        lastTxSignature = txSig;
        Serial.println("✅ Transaction sent!");
        Serial.println("   Signature: " + txSig);
    } else {
        Serial.println("❌ Transaction failed");
    }
}

bool confirmTransaction(const String& txSignature) {
    if (txSignature.isEmpty()) {
        Serial.println("⚠️ No signature to confirm");
        return false;
    }
    
    Serial.println("\n=== 🔹 Confirming ===");
    Serial.println("   Sig: " + txSignature.substring(0, 16) + "...");
    
    if (solana.confirmTransaction(txSignature, 15000)) {
        Serial.println("✅ Confirmed");
        return true;
    } else {
        Serial.println("❌ Not confirmed");
        return false;
    }
}

void checkAccountExists() {
    Serial.println("\n Checking Account");
    Serial.println("   PDA: " + derivedPDA);
    
    uint64_t balance;
    if (solana.getSolBalance(derivedPDA, balance)) {
        Serial.printf("   Balance: %llu lamports\n", balance);
        if (balance > 0) {
            Serial.println("   ✅ Account exists");
            initDone = true;
        }
    } else {
        Serial.println("   ⚠️ Account not found");
    }
}

void callInitialize() {
    Serial.println("\nInitializing");
    
    std::vector<uint8_t> payload;
    sendAnchorInstructionWithPDA("initialize", payload);
    
    delay(3000);
    
    if (confirmTransaction(lastTxSignature)) {
        initDone = true;
        Serial.println("✅ Init successful");
    } else {
        Serial.println("⚠️ Init failed may already exist");
        initDone = true;
    }
}

void callUpdateTemperature(int64_t temperature, int64_t humidity) {
    Serial.println("Sensor Update");
    Serial.printf("🌡️  %.1f °C\n", temperature/10.0);
    Serial.printf("💧 %.1f %%\n", humidity/10.0);
    
    std::vector<uint8_t> payload;
    std::vector<uint8_t> tempEncoded = encodeU64LE((uint64_t)temperature);
    std::vector<uint8_t> humidityEncoded = encodeU64LE((uint64_t)humidity);

    payload.insert(payload.end(), tempEncoded.begin(), tempEncoded.end());
    payload.insert(payload.end(), humidityEncoded.begin(), humidityEncoded.end());
    
    sendAnchorInstructionWithPDA("update_temperature", payload);
    
    delay(3000);
    confirmTransaction(lastTxSignature);
}

void setup() {
    Serial.begin(115200);
    delay(2000);

    Serial.println("📡 WiFi connecting...");
    WiFi.begin(ssid, password);
    
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    
    Serial.println("\n✅ WiFi: " + WiFi.localIP().toString());

    dht.begin();
    Serial.println("✅ DHT11 ready");
    
    delay(2000);

    if (!deriveTempDataPDA(derivedPDA, pdaBump)) {
        Serial.println("❌ FATAL: No PDA");
        while(1) delay(1000);
    }

    delay(2000);

    checkAccountExists();
    
    if (!initDone) {
        delay(2000);
        callInitialize();
    }
    
    Serial.println("\n✅ Setup done\n");
}

void loop() {
    if (!initDone) {
        delay(5000);
        return;
    }

    delay(5000);

    float h = dht.readHumidity();
    float t = dht.readTemperature();

    if (isnan(h) || isnan(t)) {
        Serial.println("❌ Sensor error");
        return;
    }

    int64_t temperature = (int64_t)(t * 10);
    int64_t humidity = (int64_t)(h * 10);

    callUpdateTemperature(temperature, humidity);
}