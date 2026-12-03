"""Host-side flasher for the SkyRC B6neo in System Upgrade mode.

Plan to use the stock Charger Master E update flow in
reverse-engineering/chargemaster_e/Charger_Master_E as the protocol reference.
This tool will own device discovery, image validation, transfer progress, and
failure reporting. Confirm the updater's expected image format and what it
verifies before connecting the raw build output to an upload flow.
"""
