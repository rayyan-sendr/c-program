#!/usr/bin/env node

const fs = require('fs');
const path = require('path');
const banking = require('./banking');

const TEST_DIR = path.join(__dirname, 'test_run');

function clean() {
  try {
    fs.rmSync(TEST_DIR, { recursive: true, force: true });
  } catch (err) {}
}

function setup() {
  clean();
  fs.mkdirSync(TEST_DIR, { recursive: true });
  process.chdir(TEST_DIR);
}

async function runTests() {
  console.log('Setting up test environment...');
  setup();
  
  let passed = 0;
  let failed = 0;
  
  // Test 1: User registration
  console.log('\n=== Test 1: User Registration ===');
  try {
    const result = await banking.registerUser('testuser', 1234);
    if (result === banking.STATUS.SUCCESS) {
      console.log('✓ User registered');
      passed++;
    } else {
      console.log('✗ Failed:', result);
      failed++;
    }
  } catch (err) {
    console.log('✗ Error:', err.message);
    failed++;
  }
  
  // Test 2: Duplicate registration
  console.log('\n=== Test 2: Duplicate Registration ===');
  try {
    const result = await banking.registerUser('testuser', 1234);
    if (result === banking.STATUS.USER_EXISTS) {
      console.log('✓ Duplicate blocked');
      passed++;
    } else {
      console.log('✗ Should have failed:', result);
      failed++;
    }
  } catch (err) {
    console.log('✗ Error:', err.message);
    failed++;
  }
  
  // Test 3: Login
  console.log('\n=== Test 3: Login ===');
  try {
    const result = await banking.loginUser('testuser', 1234);
    if (result === banking.STATUS.SUCCESS) {
      console.log('✓ User logged in');
      passed++;
    } else {
      console.log('✗ Failed:', result);
      failed++;
    }
  } catch (err) {
    console.log('✗ Error:', err.message);
    failed++;
  }
  
  // Test 4: Get balance
  console.log('\n=== Test 4: Get Balance ===');
  try {
    const balance = await banking.getBalance('testuser');
    if (balance === banking.INITIAL_BALANCE) {
      console.log('✓ Initial balance correct:', balance);
      passed++;
    } else {
      console.log('✗ Wrong balance:', balance);
      failed++;
    }
  } catch (err) {
    console.log('✗ Error:', err.message);
    failed++;
  }
  
  // Test 5: Register second user
  console.log('\n=== Test 5: Register Second User ===');
  try {
    const result = await banking.registerUser('testuser2', 5678);
    await banking.loginUser('testuser2', 5678);
    if (result === banking.STATUS.SUCCESS) {
      console.log('✓ Second user registered');
      passed++;
    } else {
      console.log('✗ Failed:', result);
      failed++;
    }
  } catch (err) {
    console.log('✗ Error:', err.message);
    failed++;
  }
  
  // Test 6: Transfer money
  console.log('\n=== Test 6: Transfer Money ===');
  try {
    const result = await banking.transferMoney('testuser', 'testuser2', 500);
    if (result === banking.STATUS.SUCCESS) {
      console.log('✓ Transfer successful');
      passed++;
    } else {
      console.log('✗ Failed:', result);
      failed++;
    }
  } catch (err) {
    console.log('✗ Error:', err.message);
    failed++;
  }
  
  // Test 7: Verify balance after transfer
  console.log('\n=== Test 7: Verify Balances ===');
  try {
    const senderBalance = await banking.getBalance('testuser');
    const receiverBalance = await banking.getBalance('testuser2');
    if (senderBalance === 9500 && receiverBalance === 10500) {
      console.log('✓ Balances correct:', senderBalance, receiverBalance);
      passed++;
    } else {
      console.log('✗ Wrong balances:', senderBalance, receiverBalance);
      failed++;
    }
  } catch (err) {
    console.log('✗ Error:', err.message);
    failed++;
  }
  
  // Test 8: Same account transfer
  console.log('\n=== Test 8: Same Account Transfer ===');
  try {
    const result = await banking.transferMoney('testuser', 'testuser', 100);
    if (result === banking.STATUS.SAME_ACCOUNT) {
      console.log('✓ Same account transfer blocked');
      passed++;
    } else {
      console.log('✗ Should have failed:', result);
      failed++;
    }
  } catch (err) {
    console.log('✗ Error:', err.message);
    failed++;
  }
  
  // Test 9: Invalid PIN
  console.log('\n=== Test 9: Invalid PIN ===');
  try {
    const result = await banking.registerUser('user3', 99);
    if (result === banking.STATUS.INVALID_PIN) {
      console.log('✓ Invalid PIN blocked');
      passed++;
    } else {
      console.log('✗ Should have failed:', result);
      failed++;
    }
  } catch (err) {
    console.log('✗ Error:', err.message);
    failed++;
  }
  
  console.log('\n=================================');
  console.log(`Passed: ${passed}/${passed + failed}`);
  console.log('=================================');
  
  await banking.logoutUser();
  clean();
  
  if (failed === 0) {
    console.log('\n✓ All tests passed!');
    process.exit(0);
  } else {
    console.log('\n✗ Some tests failed!');
    process.exit(1);
  }
}

runTests().catch(err => {
  console.error('Test error:', err);
  clean();
  process.exit(1);
});