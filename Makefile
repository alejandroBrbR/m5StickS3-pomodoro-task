# Common commands for the Hourglass Pomodoro firmware (M5StickS3).
# Run `make help` to list them.

ENV  ?= m5stick-s3
# Use `pio` from PATH, falling back to the uv tool install location.
PIO  ?= $(shell command -v pio 2>/dev/null || echo $(HOME)/.local/bin/pio)
# Optional serial port, e.g. `make upload PORT=/dev/cu.usbmodem1101`
PORT ?=

PORT_FLAG := $(if $(PORT),--upload-port $(PORT),)
MON_FLAG  := $(if $(PORT),--port $(PORT),)

.DEFAULT_GOAL := help
.PHONY: help setup secrets build upload monitor flash clean erase size devices screenshots web-preview

help: ## Show this help
	@grep -E '^[a-zA-Z_-]+:.*?## ' $(MAKEFILE_LIST) | awk 'BEGIN{FS=":.*?## "}{printf "  \033[36m%-10s\033[0m %s\n", $$1, $$2}'

setup: ## Install PlatformIO (via uv, or pip if uv is missing)
	@if command -v uv >/dev/null 2>&1; then uv tool install platformio; \
	else python3 -m pip install --user platformio; fi
	@$(PIO) --version

secrets: ## Create include/secrets.h from the example (won't overwrite)
	@if [ -f include/secrets.h ]; then echo "include/secrets.h already exists"; \
	else cp include/secrets.example.h include/secrets.h && echo "Created include/secrets.h - edit it with your WiFi"; fi

build: ## Compile the firmware
	$(PIO) run -e $(ENV)

upload: ## Compile and flash to the device
	$(PIO) run -e $(ENV) -t upload $(PORT_FLAG)

monitor: ## Open the serial monitor (Ctrl+C to exit)
	$(PIO) device monitor -e $(ENV) $(MON_FLAG)

flash: upload monitor ## Flash, then open the serial monitor

size: ## Show firmware memory usage
	$(PIO) run -e $(ENV) -t size

devices: ## List connected serial ports
	$(PIO) device list

clean: ## Remove build output
	$(PIO) run -e $(ENV) -t clean

erase: ## Erase the whole flash (deletes saved history and settings!)
	@read -p "This erases all saved data on the device. Continue? [y/N] " a; [ "$$a" = "y" ] || exit 1
	$(PIO) run -e $(ENV) -t erase $(PORT_FLAG)

SHOTS_TMP := .pio/screenshots
CHROME    ?= $(firstword $(wildcard $(HOME)/Library/Caches/ms-playwright/chromium_headless_shell-*/chrome-headless-shell-*/chrome-headless-shell) $(shell command -v chromium google-chrome 2>/dev/null))

screenshots: ## Render device screens (and the web UI) to docs/screenshots
	$(PIO) run -e screenshots
	@mkdir -p $(SHOTS_TMP)
	.pio/build/screenshots/program $(SHOTS_TMP)
	uv run -q --with pillow python -I sim/to_png.py $(SHOTS_TMP) docs/screenshots
	@if [ -n "$(CHROME)" ]; then \
		python3 -I sim/web_preview.py 8765 >/dev/null 2>&1 & pid=$$!; sleep 1; \
		"$(CHROME)" --headless --hide-scrollbars --force-device-scale-factor=2 --window-size=900,580 \
			--virtual-time-budget=3000 --screenshot=docs/screenshots/web.png http://127.0.0.1:8765/ 2>/dev/null; \
		kill $$pid; \
	else echo "No headless Chromium found: skipping web.png (set CHROME=/path/to/chrome)"; fi

web-preview: ## Serve the web UI locally with sample data (http://127.0.0.1:8765)
	python3 -I sim/web_preview.py 8765
