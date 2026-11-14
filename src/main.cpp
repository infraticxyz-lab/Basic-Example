#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "Infratic-lib.h"
#include "secrets.h" // copy from include/secrets.example.h

// ============================================================================
// == 1. USER SETTINGS ==
// ============================================================================

// --- WiFi Settings ---
const char *WIFI_SSID = SECRET_WIFI_SSID;
const char *WIFI_PASS = SECRET_WIFI_PASS;

// --- Solana Settings (DEVNET) ---
const String RPC_URL = "https://api.devnet.solana.com";

// Deployed X402 escrow program
const String MY_ESCROW_PROGRAM_ID = "3kk7vGfWwT7Uq7M6uV5cfSyXodbsr7Py6gmBYDCMvstQ";

// --- DEVNET Wallets (MUST HAVE DEVNET SOL!) ---

// 1. BUYER
const String BUYER_PRIVATE_KEY_B58 = SECRET_BUYER_PRIVATE_KEY_B58;
const String BUYER_PUBLIC_KEY_B58 = "U2Ap2uLGYVPR6MLmwCoo3jLEZJC4ktNjoPxBcCKJAvo";

// 2. SELLER
const String SELLER_PRIVATE_KEY_B58 = SECRET_SELLER_PRIVATE_KEY_B58;
const String SELLER_PUBLIC_KEY_B58 = "EGe9wu8a2akz8jT8EXJtPpZvuuHNFvBMewKPzYNZL7oN";

// 3. AUTHORITY (for force_close)
const String AUTHORITY_PRIVATE_KEY_B58 = SECRET_AUTHORITY_PRIVATE_KEY_B58;
const String AUTHORITY_PUBLIC_KEY_B58 = "AUTHORITY_PUBLIC_KEY_BASE58";

// ============================================================================
// == 2. LIBRARY SETUP ==
// ============================================================================

Infratic solana(RPC_URL);

// ============================================================================
// == 3. WIFI CONNECTION ==
// ============================================================================

void setupWiFi()
{
    Serial.println();
    Serial.print("🌐 Connecting to WiFi: ");
    Serial.print(WIFI_SSID);

    WiFi.begin(WIFI_SSID, WIFI_PASS);
    
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20)
    {
        delay(500);
        Serial.print(".");
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED)
    {
        Serial.println("\n✅ WiFi connected!");
        Serial.print("   IP Address: ");
        Serial.println(WiFi.localIP());
    }
    else
    {
        Serial.println("\n❌ WiFi connection failed!");
    }
}

// ============================================================================
// == 4. HELPERS ==
// ============================================================================

/**
 * @brief Prints the escrow status
 */
void printEscrowStatus(EscrowStatus status)
{
    Serial.print("   📊 Status: ");
    switch (status)
    {
    case EscrowStatus::Active:
        Serial.println("Active");
        break;
    case EscrowStatus::Completed:
        Serial.println("Completed");
        break;
    case EscrowStatus::Cancelled:
        Serial.println("Cancelled");
        break;
    case EscrowStatus::Disputed:
        Serial.println("Disputed");
        break;
    case EscrowStatus::ForceClosed:
        Serial.println("ForceClosed");
        break;
    default:
        Serial.println("Unknown");
        break;
    }
}

/**
 * @brief Checks a wallet balance
 */
bool checkBalance(const String &pubkey, const String &name, uint64_t requiredAmount = 0)
{
    uint64_t balance;
    if (!solana.getSolBalance(pubkey, balance))
    {
        Serial.println("❌ Could not read balance: " + name);
        return false;
    }

    double sol = balance / 1000000000.0;
    Serial.printf("💰 %s Balance: %.4f SOL (%llu lamports)\n", 
                 name.c_str(), sol, balance);

    if (requiredAmount > 0 && balance < requiredAmount)
    {
        Serial.printf("❌ Insufficient balance! Required: %llu lamports\n", requiredAmount);
        return false;
    }

    return true;
}

// ============================================================================
// == 5. SCENARIO: HAPPY PATH ==
// ============================================================================

void run_happy_path_scenario()
{
    Serial.println("\n" + String('=').substring(0, 60));
    Serial.println("=== SCENARIO: HAPPY PATH ===");
    Serial.println(String('=').substring(0, 60));

    // --- Parameters ---
    // ✅ Unique order ID for every test
    String orderId = "v9" + String((uint32_t)millis()) + "_" + String(random(1000, 9999));
    uint64_t amount = 10000000; // 0.01 SOL
    int64_t expiration = 180;   // 180 seconds (3 minutes)

    Serial.println("\n📦 Order Info:");
    Serial.println("   Order ID: " + orderId);
    Serial.printf("   Amount: 0.01 SOL (%llu lamports)\n", amount);
    Serial.printf("   Duration: %lld seconds\n", expiration);

    // --- Balance Check ---
    Serial.println("\n💰 Balance Checks:");
    uint64_t requiredTotal = amount + 6000000; // amount + rent (~0.006 SOL)
    
    if (!checkBalance(BUYER_PUBLIC_KEY_B58, "Buyer", requiredTotal))
    {
        Serial.println("\n⚠️  Buyer does not have enough SOL!");
        Serial.println("   Get devnet SOL: https://solfaucet.com");
        return;
    }
    
    checkBalance(SELLER_PUBLIC_KEY_B58, "Seller");

    // --- 1. CREATE ESCROW ---
    Serial.println("\n" + String('-').substring(0, 60));
    Serial.println("STEP 1: Create Escrow (Buyer)");
    Serial.println(String('-').substring(0, 60));

    EscrowCreateResult createResult = solana.escrow_create(
        BUYER_PRIVATE_KEY_B58,
        BUYER_PUBLIC_KEY_B58,
        SELLER_PUBLIC_KEY_B58,
        amount,
        orderId,
        expiration);

    if (!createResult.success)
    {
        Serial.println("\n❌ ERROR: Could not create escrow!");
        Serial.println("   Reason: " + createResult.errorMessage);
        return;
    }

    String escrowPda = createResult.escrowPDA;
    Serial.println("\n✅ Escrow created successfully!");
    Serial.println("   PDA: " + escrowPda);
    Serial.println("   Tx: " + createResult.txSignature);

    delay(8000); // wait for the chain to catch up

    // --- 2. STATUS CHECK (Initial) ---
    Serial.println("\n" + String('-').substring(0, 60));
    Serial.println("STEP 2: Initial Status Check");
    Serial.println(String('-').substring(0, 60));

    EscrowAccountResult accountResult = solana.getEscrowAccount(escrowPda, "confirmed");

    if (!accountResult.success)
    {
        Serial.println("❌ Could not read escrow account: " + accountResult.errorMessage);
        return;
    }

    Serial.println("✅ Escrow Info:");
    printEscrowStatus(accountResult.account.status);
    Serial.println("   Buyer: " + accountResult.account.buyer);
    Serial.println("   Seller: " + accountResult.account.seller);
    Serial.printf("   Amount: %llu lamports\n", accountResult.account.amount);
    Serial.printf("   Created: %lld\n", accountResult.account.createdAt);
    Serial.printf("   Expires: %lld\n", accountResult.account.expiresAt);

    // --- 3. CONFIRM DELIVERY (Seller) ---
    Serial.println("\n" + String('-').substring(0, 60));
    Serial.println("STEP 3: Confirm Delivery (Seller)");
    Serial.println(String('-').substring(0, 60));

    String proof = "DELIVERY_PROOF_" + String((uint32_t)millis());
    Serial.println("📦 Shipment Tracking: " + proof);

    EscrowTxResult confirmResult = solana.escrow_confirmDelivery(
        SELLER_PRIVATE_KEY_B58,
        SELLER_PUBLIC_KEY_B58,
        escrowPda,
        proof);

    if (!confirmResult.success)
    {
        Serial.println("❌ Could not confirm delivery: " + confirmResult.errorMessage);
        return;
    }

    Serial.println("✅ Delivery confirmed!");
    Serial.println("   Tx: " + confirmResult.txSignature);

    delay(8000);

    // --- 4. STATUS CHECK (After Confirmation) ---
    Serial.println("\n" + String('-').substring(0, 60));
    Serial.println("STEP 4: Status Check After Confirmation");
    Serial.println(String('-').substring(0, 60));

    delay(10000);

    accountResult = solana.getEscrowAccount(escrowPda, "confirmed");

    if (accountResult.success)
    {
        Serial.println("✅ Current Status:");
        Serial.println("   Delivery Confirmed: " + String(accountResult.account.deliveryConfirmed ? "✅ YES" : "❌ NO"));
        Serial.println("   Proof: " + accountResult.account.proofHash);
    }

    // --- 5. RELEASE ESCROW (Buyer) ---
    Serial.println("\n" + String('-').substring(0, 60));
    Serial.println("STEP 5: Release Escrow (Buyer)");
    Serial.println(String('-').substring(0, 60));

    EscrowTxResult releaseResult = solana.escrow_release(
        BUYER_PRIVATE_KEY_B58,
        BUYER_PUBLIC_KEY_B58,
        SELLER_PUBLIC_KEY_B58,
        escrowPda);

    if (!releaseResult.success)
    {
        Serial.println("❌ Could not release escrow: " + releaseResult.errorMessage);
        return;
    }

    Serial.println("✅ Payment sent to the seller!");
    Serial.println("   Tx: " + releaseResult.txSignature);

    delay(8000);

    // --- 6. FINAL STATUS CHECK ---
    Serial.println("\n" + String('-').substring(0, 60));
    Serial.println("STEP 6: Final Status Check");
    Serial.println(String('-').substring(0, 60));

    accountResult = solana.getEscrowAccount(escrowPda, "finalized");

    if (accountResult.success)
    {
        Serial.println("✅ Final Status:");
        printEscrowStatus(accountResult.account.status);
    }

    // --- Balance Check (Final) ---
    Serial.println("\n💰 Balances After Transaction:");
    checkBalance(BUYER_PUBLIC_KEY_B58, "Buyer");
    checkBalance(SELLER_PUBLIC_KEY_B58, "Seller");

    Serial.println("\n" + String('=').substring(0, 60));
    Serial.println("✅ HAPPY PATH SCENARIO COMPLETED!");
    Serial.println(String('=').substring(0, 60));
}

// ============================================================================
// == 6. SCENARIO: CANCEL ==
// ============================================================================

void run_cancel_scenario()
{
    Serial.println("\n" + String('=').substring(0, 60));
    Serial.println("=== SCENARIO: CANCEL ===");
    Serial.println(String('=').substring(0, 60));

    String orderId = "cancel_order_" + String((uint32_t)millis());
    uint64_t amount = 5000000; // 0.005 SOL
    int64_t expiration = 30;   // 30 seconds (short for testing)

    Serial.println("\n📦 Order Info:");
    Serial.println("   Order ID: " + orderId);
    Serial.printf("   Amount: 0.005 SOL (%llu lamports)\n", amount);
    Serial.printf("   Duration: %lld seconds\n", expiration);

    // --- 1. CREATE ESCROW ---
    Serial.println("\n--- STEP 1: Create Escrow ---");
    
    EscrowCreateResult createResult = solana.escrow_create(
        BUYER_PRIVATE_KEY_B58,
        BUYER_PUBLIC_KEY_B58,
        SELLER_PUBLIC_KEY_B58,
        amount,
        orderId,
        expiration);

    if (!createResult.success)
    {
        Serial.println("❌ Could not create escrow: " + createResult.errorMessage);
        return;
    }

    String escrowPda = createResult.escrowPDA;
    Serial.println("✅ Escrow created: " + escrowPda);

    // --- 2. WAIT FOR EXPIRATION ---
    Serial.printf("\n⏳ Waiting %lld seconds...\n", expiration + 5);
    delay((expiration + 5) * 1000);
    Serial.println("✅ Wait finished.");

    // --- 3. CANCEL ESCROW ---
    Serial.println("\n--- STEP 3: Cancel Escrow ---");
    
    EscrowTxResult cancelResult = solana.escrow_cancel(
        BUYER_PRIVATE_KEY_B58,
        BUYER_PUBLIC_KEY_B58,
        escrowPda);

    if (!cancelResult.success)
    {
        Serial.println("❌ Could not cancel: " + cancelResult.errorMessage);
        return;
    }

    Serial.println("✅ Escrow cancelled, funds refunded!");
    Serial.println("   Tx: " + cancelResult.txSignature);

    Serial.println("\n" + String('=').substring(0, 60));
    Serial.println("✅ CANCEL SCENARIO COMPLETED!");
    Serial.println(String('=').substring(0, 60));
}

// ============================================================================
// == 7. SCENARIO: DISPUTE ==
// ============================================================================

void run_dispute_scenario()
{
    Serial.println("\n" + String('=').substring(0, 60));
    Serial.println("=== SCENARIO: DISPUTE ===");
    Serial.println(String('=').substring(0, 60));

    String orderId = "dispute_order_" + String((uint32_t)millis());
    uint64_t amount = 8000000; // 0.008 SOL
    int64_t expiration = 300;  // 5 minutes

    // --- 1. CREATE ESCROW ---
    Serial.println("\n--- STEP 1: Create Escrow ---");
    
    EscrowCreateResult createResult = solana.escrow_create(
        BUYER_PRIVATE_KEY_B58,
        BUYER_PUBLIC_KEY_B58,
        SELLER_PUBLIC_KEY_B58,
        amount,
        orderId,
        expiration);

    if (!createResult.success)
    {
        Serial.println("❌ Could not create escrow: " + createResult.errorMessage);
        return;
    }

    String escrowPda = createResult.escrowPDA;
    Serial.println("✅ Escrow created: " + escrowPda);

    delay(8000);

    // --- 2. INITIATE DISPUTE ---
    Serial.println("\n--- STEP 2: Initiate Dispute ---");
    
    String reason = "Item arrived damaged";
    String evidence = "https://example.com/photo-evidence.jpg";

    EscrowTxResult disputeResult = solana.escrow_initiateDispute(
        SELLER_PRIVATE_KEY_B58,
        SELLER_PUBLIC_KEY_B58,
        escrowPda,
        reason,
        evidence);

    if (!disputeResult.success)
    {
        Serial.println("❌ Could not initiate dispute: " + disputeResult.errorMessage);
        return;
    }

    Serial.println("✅ Dispute recorded!");
    Serial.println("   Reason: " + reason);
    Serial.println("   Proof: " + evidence);

    Serial.println("\n" + String('=').substring(0, 60));
    Serial.println("✅ DISPUTE SCENARIO COMPLETED!");
    Serial.println(String('=').substring(0, 60));
}

// ============================================================================
// == 8. SETUP AND LOOP ==
// ============================================================================

void setup()
{
    Serial.begin(115200);
    while (!Serial)
        ;
    delay(1000);

    Serial.println("\n\n");
    Serial.println("╔════════════════════════════════════════════════════════╗");
    Serial.println("║       X402 ESCROW PROTOCOL - ESP32 TEST SUITE         ║");
    Serial.println("║              Solana Devnet Integration                ║");
    Serial.println("╚════════════════════════════════════════════════════════╝");

    // 1. WiFi connection
    setupWiFi();

    if (WiFi.status() != WL_CONNECTED)
    {
        Serial.println("❌ WiFi connection required! Program stopped.");
        while (true)
            delay(1000);
    }

    // 2. Library settings
    solana.setEscrowProgramId(MY_ESCROW_PROGRAM_ID);
    Serial.println("\n✅ X402 Escrow Program ID set");
    Serial.println("   Program: " + MY_ESCROW_PROGRAM_ID);

    delay(2000);
}

void loop()
{
    Serial.println("\n\n>>> STARTING TEST <<<\n");

    // ==========================================================
    // CHOOSE THE SCENARIO TO RUN
    // ==========================================================

    // Option 1: Happy path (successful flow)
    run_happy_path_scenario();

    // Option 2: Cancel scenario
    // run_cancel_scenario();

    // Option 3: Dispute scenario
    // run_dispute_scenario();

    // ==========================================================

    Serial.println("\n\n╔════════════════════════════════════════════════════════╗");
    Serial.println("║              TEST COMPLETED                            ║");
    Serial.println("║   Press RESET on the ESP32 to run again               ║");
    Serial.println("╚════════════════════════════════════════════════════════╝\n");

    // Endless loop (prevents re-running)
    while (true)
    {
        delay(10000);
    }
}