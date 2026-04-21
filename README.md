# Banking CLI Application

A command-line banking application with ACID-compliant file-based storage, user authentication with 4-digit PIN, and transaction limits.

## Features

- **User Registration & Login**: 4-digit PIN authentication (1000-9999)
- **Persistent Storage**: ACID-compliant file-based database using file locking
- **Initial Balance**: Each new user starts with 10,000.00
- **Transaction Limits**:
  - Per transaction: max 5,000.00
  - Daily limit: 10,000.00
  - Monthly limit: 30,000.00
- **Edge Cases Handled**:
  - File locking for concurrent access
  - Atomic transactions (write to temp file, then rename)
  - Same-account transfer prevention

## Installation

```bash
npm install
```

## Usage

```bash
node banking.js
```

### Menu Options

**Not Logged In:**
- 1. Register - Create a new account
- 2. Login - Login to existing account
- 0. Exit

**Logged In:**
- 1. Check Balance - View account balance and limits
- 2. Transfer Money - Send money to another user
- 3. Transaction History - View recent transactions
- 4. Logout - Logout from account
- 0. Exit

## Database Files

- `banking.db` - User account data (JSON)
- `transactions.db` - Transaction history (JSON)
- `.locks/` - Lock files for ACID transactions

## Architecture

### ACID Implementation

1. **Atomicity**: Transactions use temp files and atomic rename (`fs.promises.rename`)
2. **Consistency**: All operations validate before execution
3. **Isolation**: File locking prevents race conditions
4. **Durability**: Data written to disk after each transaction

### Security

- PIN must be exactly 4 digits (1000-9999)
- File locking prevents double-spend attacks
- Input validation on all user inputs

## Running Tests

```bash
node test.js
```

## Project Structure

```
.
├── banking.js         # Main CLI application
├── package.json     # NPM configuration
├── README.md       # This file
└── test.js        # Basic tests
```

## Example Session

```
Welcome to Banking CLI!

========== Banking CLI ==========
Not logged in
1. Register
2. Login
0. Exit
=================================
Choice: 1

=== User Registration ===
Username: john
PIN (4-digit, 1000-9999): 1234
Registration successful! Initial balance: 10000.00

...

=== User Login ===
Username: john
PIN: 1234
Login successful!

...

=== Account Balance ===
Username: john
Balance: 10000.00
Daily spent: 0.00 / 10000.00
Monthly spent: 0.00 / 30000.00
```

## License

MIT