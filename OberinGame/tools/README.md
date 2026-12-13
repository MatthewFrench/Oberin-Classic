# Tools

- [Build and package](../../BUILDING.md) the native client and server
- [Create an account](../../HOSTING.md#terminal-account-creation) with `create_account.py`
- [Create an administrator](../../HOSTING.md#create-the-first-administrator) with `bootstrap_admin.py`
- [Inspect Classic Mac resources](rsrcdump/README.md) with `rsrcdump`
- [Run the account-service integration check](ci/README.md)

The account helpers require Python 3.8+ and use its standard library. Administrator promotion is an offline operation: stop the server and back up its writable root first.
