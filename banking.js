#!/usr/bin/env node

const fs = require('fs');
const path = require('path');
const readline = require('readline');

const INITIAL_BALANCE = 10000.0;
const MAX_PIN = 9999;
const MIN_PIN = 1000;
const MAX_TRANSACTION_AMOUNT = 5000.0;
const MAX_DAILY_LIMIT = 10000.0;
const MAX_MONTHLY_LIMIT = 30000.0;

const DB_FILE = 'banking.db';
const TX_FILE = 'transactions.db';
const LOCK_FILE = 'banking.lock';

let currentUser = null;
let lockCount = 0;

const STATUS = {
  SUCCESS: 'SUCCESS',
  INVALID_PIN: 'INVALID_PIN',
  INSUFFICIENT_FUNDS: 'INSUFFICIENT_FUNDS',
  USER_NOT_FOUND: 'USER_NOT_FOUND',
  USER_EXISTS: 'USER_EXISTS',
  INVALID_AMOUNT: 'INVALID_AMOUNT',
  DAILY_LIMIT_EXCEEDED: 'DAILY_LIMIT_EXCEEDED',
  MONTHLY_LIMIT_EXCEEDED: 'MONTHLY_LIMIT_EXCEEDED',
  SAME_ACCOUNT: 'SAME_ACCOUNT',
  FILE_ERROR: 'FILE_ERROR',
  LOCK_ERROR: 'LOCK_ERROR',
  ALREADY_LOGGED_IN: 'ALREADY_LOGGED_IN'
};

function getCurrentDate() {
  const now = new Date();
  return {
    day: now.getDate(),
    month: now.getMonth() + 1,
    year: now.getFullYear(),
    timestamp: now.getTime()
  };
}

function generateTransactionId(username) {
  const date = getCurrentDate();
  return `${username}_${date.timestamp}_${Math.random().toString(36).substr(2, 9)}`;
}

async function acquireLock() {
  const lockDir = path.join(__dirname, '.locks');
  
  try {
    await fs.promises.mkdir(lockDir, { recursive: true });
  } catch (err) {}
  
  const lockPath = path.join(lockDir, LOCK_FILE);
  const startTime = Date.now();
  const timeout = 5000;
  
  while (Date.now() - startTime < timeout) {
    try {
      await fs.promises.writeFile(lockPath, String(process.pid), { flag: 'wx' });
      lockCount++;
      return true;
    } catch (err) {
      if (err.code === 'EEXIST') {
        try {
          const pid = parseInt(await fs.promises.readFile(lockPath, 'utf8'), 10);
          try {
            process.kill(pid, 0);
          } catch {
            await fs.promises.unlink(lockPath).catch(() => {});
            continue;
          }
        } catch {
          await fs.promises.unlink(lockPath).catch(() => {});
          continue;
        }
        await new Promise(r => setTimeout(r, 50));
        continue;
      }
      await new Promise(r => setTimeout(r, 50));
    }
  }
  return false;
}

async function releaseLock() {
  if (lockCount > 0) {
    const lockPath = path.join(__dirname, '.locks', LOCK_FILE);
    try {
      const pid = await fs.promises.readFile(lockPath, 'utf8');
      if (parseInt(pid, 10) === process.pid) {
        await fs.promises.unlink(lockPath);
      }
    } catch (err) {}
    lockCount--;
  }
}

async function readUsers() {
  try {
    const data = await fs.promises.readFile(DB_FILE, 'utf8');
    return JSON.parse(data);
  } catch (err) {
    return [];
  }
}

async function writeUsers(users) {
  const tempFile = DB_FILE + '.tmp';
  await fs.promises.writeFile(tempFile, JSON.stringify(users, null, 2));
  await fs.promises.rename(tempFile, DB_FILE);
}

async function findUser(username) {
  const users = await readUsers();
  return users.find(u => u.username === username);
}

async function readTransactions() {
  try {
    const data = await fs.promises.readFile(TX_FILE, 'utf8');
    return JSON.parse(data);
  } catch (err) {
    return [];
  }
}

async function writeTransactions(txs) {
  const tempFile = TX_FILE + '.tmp';
  await fs.promises.writeFile(tempFile, JSON.stringify(txs, null, 2));
  await fs.promises.rename(tempFile, TX_FILE);
}

async function registerUser(username, pin) {
  if (pin < MIN_PIN || pin > MAX_PIN) {
    return STATUS.INVALID_PIN;
  }
  
  const existing = await findUser(username);
  if (existing) {
    return STATUS.USER_EXISTS;
  }
  
  if (!await acquireLock()) {
    return STATUS.LOCK_ERROR;
  }
  
  try {
    const users = await readUsers();
    const newUser = {
      username,
      pin,
      balance: INITIAL_BALANCE,
      dailySpent: 0,
      monthlySpent: 0,
      lastTransactionDay: 0,
      lastTransactionMonth: 0,
      loggedIn: false,
      createdAt: getCurrentDate().timestamp
    };
    
    users.push(newUser);
    await writeUsers(users);
    
    return STATUS.SUCCESS;
  } finally {
    await releaseLock();
  }
}

async function loginUser(username, pin) {
  if (!await acquireLock()) {
    return STATUS.LOCK_ERROR;
  }
  
  try {
    const users = await readUsers();
    const userIndex = users.findIndex(u => u.username === username);
    
    if (userIndex === -1) {
      return STATUS.USER_NOT_FOUND;
    }
    
    const user = users[userIndex];
    
    if (user.pin !== pin) {
      return STATUS.INVALID_PIN;
    }
    
    if (user.loggedIn) {
      return STATUS.ALREADY_LOGGED_IN;
    }
    
    const date = getCurrentDate();
    
    if (user.lastTransactionDay !== date.day) {
      user.dailySpent = 0;
    }
    
    if (user.lastTransactionMonth !== date.month) {
      user.monthlySpent = 0;
    }
    
    user.loggedIn = true;
    users[userIndex] = user;
    await writeUsers(users);
    
    currentUser = users[userIndex];
    return STATUS.SUCCESS;
  } finally {
    await releaseLock();
  }
}

async function logoutUser() {
  if (!currentUser) return;
  
  if (!await acquireLock()) {
    return;
  }
  
  try {
    const users = await readUsers();
    const userIndex = users.findIndex(u => u.username === currentUser.username);
    
    if (userIndex !== -1) {
      users[userIndex].loggedIn = false;
      await writeUsers(users);
    }
    
    currentUser = null;
  } finally {
    await releaseLock();
  }
}

async function getBalance(username) {
  const user = await findUser(username);
  if (!user) return null;
  return user.balance;
}

async function transferMoney(sender, receiver, amount) {
  if (sender === receiver) {
    return STATUS.SAME_ACCOUNT;
  }
  
  if (amount <= 0 || amount > MAX_TRANSACTION_AMOUNT) {
    return STATUS.INVALID_AMOUNT;
  }
  
  const senderUser = await findUser(sender);
  const receiverUser = await findUser(receiver);
  
  if (!senderUser) return STATUS.USER_NOT_FOUND;
  if (!receiverUser) return STATUS.USER_NOT_FOUND;
  if (senderUser.balance < amount) return STATUS.INSUFFICIENT_FUNDS;
  
  const date = getCurrentDate();
  
  let senderDaily = senderUser.lastTransactionDay === date.day ? senderUser.dailySpent : 0;
  let senderMonthly = senderUser.lastTransactionMonth === date.month ? senderUser.monthlySpent : 0;
  
  if (senderDaily + amount > MAX_DAILY_LIMIT) {
    return STATUS.DAILY_LIMIT_EXCEEDED;
  }
  
  if (senderMonthly + amount > MAX_MONTHLY_LIMIT) {
    return STATUS.MONTHLY_LIMIT_EXCEEDED;
  }
  
  if (!await acquireLock()) {
    return STATUS.LOCK_ERROR;
  }
  
  try {
    const users = await readUsers();
    const senderIndex = users.findIndex(u => u.username === sender);
    const receiverIndex = users.findIndex(u => u.username === receiver);
    
    if (users[senderIndex].balance < amount) {
      return STATUS.INSUFFICIENT_FUNDS;
    }
    
    users[senderIndex].balance -= amount;
    users[receiverIndex].balance += amount;
    
    if (users[senderIndex].lastTransactionDay !== date.day) {
      users[senderIndex].dailySpent = 0;
    }
    if (users[senderIndex].lastTransactionMonth !== date.month) {
      users[senderIndex].monthlySpent = 0;
    }
    
    users[senderIndex].dailySpent += amount;
    users[senderIndex].monthlySpent += amount;
    users[senderIndex].lastTransactionDay = date.day;
    users[senderIndex].lastTransactionMonth = date.month;
    
    await writeUsers(users);
    
    const transactions = await readTransactions();
    transactions.push({
      id: generateTransactionId(sender),
      sender,
      receiver,
      amount,
      timestamp: date.timestamp,
      type: 'SEND',
      day: date.day
    });
    
    await writeTransactions(transactions);
    
    const updatedSender = await findUser(sender);
    currentUser = updatedSender;
    
    return STATUS.SUCCESS;
  } finally {
    await releaseLock();
  }
}

async function getTransactionHistory(username) {
  const transactions = await readTransactions();
  return transactions.filter(tx => 
    tx.sender === username || tx.receiver === username
  ).slice(-10).reverse();
}

function getCurrentUser() {
  return currentUser;
}

function isLoggedIn() {
  return currentUser !== null;
}

const rl = readline.createInterface({
  input: process.stdin,
  output: process.stdout
});

function ask(question) {
  return new Promise(resolve => {
    rl.question(question, answer => resolve(answer.trim()));
  });
}

async function handleRegister() {
  console.log('\n=== User Registration ===');
  const username = await ask('Username: ');
  
  if (!username) {
    console.log('Error: Username cannot be empty.');
    return;
  }
  
  const pinStr = await ask('PIN (4-digit, 1000-9999): ');
  const pin = parseInt(pinStr, 10);
  
  const result = await registerUser(username, pin);
  
  if (result === STATUS.SUCCESS) {
    console.log(`Registration successful! Initial balance: ${INITIAL_BALANCE.toFixed(2)}`);
  } else {
    console.log(`Error: ${result}`);
  }
}

async function handleLogin() {
  if (isLoggedIn()) {
    console.log('Error: Already logged in. Please logout first.');
    return;
  }
  
  console.log('\n=== User Login ===');
  const username = await ask('Username: ');
  
  if (!username) {
    console.log('Error: Username cannot be empty.');
    return;
  }
  
  const pinStr = await ask('PIN: ');
  const pin = parseInt(pinStr, 10);
  
  const result = await loginUser(username, pin);
  
  if (result === STATUS.SUCCESS) {
    console.log('Login successful!');
  } else {
    console.log(`Error: ${result}`);
  }
}

async function handleBalance() {
  const user = getCurrentUser();
  if (!user) {
    console.log('Error: Not logged in.');
    return;
  }
  
  const balance = await getBalance(user.username);
  
  console.log('\n=== Account Balance ===');
  console.log(`Username: ${user.username}`);
  console.log(`Balance: ${balance.toFixed(2)}`);
  console.log(`Daily spent: ${user.dailySpent.toFixed(2)} / ${MAX_DAILY_LIMIT.toFixed(2)}`);
  console.log(`Monthly spent: ${user.monthlySpent.toFixed(2)} / ${MAX_MONTHLY_LIMIT.toFixed(2)}`);
}

async function handleTransfer() {
  const user = getCurrentUser();
  if (!user) {
    console.log('Error: Not logged in.');
    return;
  }
  
  console.log('\n=== Transfer Money ===');
  const receiver = await ask('Recipient username: ');
  
  if (!receiver) {
    console.log('Error: Recipient username cannot be empty.');
    return;
  }
  
  const amountStr = await ask(`Amount (max ${MAX_TRANSACTION_AMOUNT.toFixed(2)}): `);
  const amount = parseFloat(amountStr);
  
  const result = await transferMoney(user.username, receiver, amount);
  
  if (result === STATUS.SUCCESS) {
    console.log(`Transfer successful! ${amount.toFixed(2)} sent to ${receiver}`);
    const balance = await getBalance(user.username);
    const updatedUser = getCurrentUser();
    updatedUser.balance = balance;
  } else {
    console.log(`Error: ${result}`);
  }
}

async function handleHistory() {
  const user = getCurrentUser();
  if (!user) {
    console.log('Error: Not logged in.');
    return;
  }
  
  const transactions = await getTransactionHistory(user.username);
  
  console.log('\n=== Transaction History ===');
  
  if (transactions.length === 0) {
    console.log('No transactions found.');
  } else {
    for (const tx of transactions) {
      const date = new Date(tx.timestamp);
      console.log(`\nID: ${tx.id}`);
      console.log(`Date: ${date.toLocaleString()}`);
      
      if (tx.sender === user.username) {
        console.log(`Type: SENT`);
        console.log(`To: ${tx.receiver}`);
        console.log(`Amount: -${tx.amount.toFixed(2)}`);
      } else {
        console.log(`Type: RECEIVED`);
        console.log(`From: ${tx.sender}`);
        console.log(`Amount: +${tx.amount.toFixed(2)}`);
      }
    }
  }
}

async function handleLogout() {
  if (!isLoggedIn()) {
    console.log('Error: Not logged in.');
    return;
  }
  
  await logoutUser();
  console.log('Logged out successfully.');
}

function displayMenu() {
  const user = getCurrentUser();
  
  console.log('\n========== Banking CLI ==========');
  
  if (user) {
    console.log(`Logged in as: ${user.username}`);
    console.log('1. Check Balance');
    console.log('2. Transfer Money');
    console.log('3. Transaction History');
    console.log('4. Logout');
    console.log('0. Exit');
    console.log('=================================');
    console.log('Choice: ');
  } else {
    console.log('Not logged in');
    console.log('1. Register');
    console.log('2. Login');
    console.log('0. Exit');
    console.log('=================================');
    console.log('Choice: ');
  }
}

async function main() {
  console.log('Welcome to Banking CLI!');
  
  while (true) {
    displayMenu();
    const choice = await ask('');
    const choiceNum = parseInt(choice, 10);
    
    const user = getCurrentUser();
    
    if (user) {
      switch (choiceNum) {
        case 1:
          await handleBalance();
          break;
        case 2:
          await handleTransfer();
          break;
        case 3:
          await handleHistory();
          break;
        case 4:
          await handleLogout();
          break;
        case 0:
          if (isLoggedIn()) {
            await logoutUser();
          }
          console.log('Goodbye!');
          rl.close();
          process.exit(0);
        default:
          console.log('Invalid choice.');
      }
    } else {
      switch (choiceNum) {
        case 1:
          await handleRegister();
          break;
        case 2:
          await handleLogin();
          break;
        case 0:
          console.log('Goodbye!');
          rl.close();
          process.exit(0);
        default:
          console.log('Invalid choice.');
      }
    }
  }
}

module.exports = {
  registerUser,
  loginUser,
  logoutUser,
  getBalance,
  transferMoney,
  getTransactionHistory,
  getCurrentUser,
  isLoggedIn,
  STATUS,
  INITIAL_BALANCE,
  MAX_PIN,
  MIN_PIN,
  MAX_TRANSACTION_AMOUNT,
  MAX_DAILY_LIMIT,
  MAX_MONTHLY_LIMIT
};

if (require.main === module) {
  main().catch(err => {
    console.error('Error:', err.message);
    rl.close();
    process.exit(1);
  });
}
