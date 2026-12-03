# Changelog

## [1.4.12] - 2026-12-03
### Added
- Defrosting sensor

## [1.4.11] - 2026-11-13
### Fixed
- Optimized climate entity registration
### Added
- Added ability to choose what firmware version to install

## [1.4.10] - 2026-10-22
### Added
- Added password to WiFi AP

## [1.4.9] - 2026-10-21
### Added
- Allow to use minimum heat feature where applicable
### Fixed
- Decreased minimal available temp in climate entity
- Fixed report of wrong airflow values

## [1.4.8] - 2026-10-15
### Fixed
- Fixed init frame comparison bug

## [1.4.7] - 2026-09-17
### Fixed
- Fixed possible buffer overflow

## [1.4.6] - 2026-09-10
### Fixed
- Fixed slow memory leak in NetworkUpdater

## [1.4.5] - 2026-08-28
### Added
- Show currently active action in HA Climate card (heating, cooling, drying, fan)

## [1.4.4] - 2026-08-03
### Fixed
- Ignore MQTT commands when controller is not initialized yet
- Do not report setpoint temp on fan mode or while sensors are not reporting valid data yet

## [1.4.3] - 2026-07-24
### Fixed
- Do not send setpoint temp immediately after controller initialization

## [1.4.2] - 2026-07-24
### Fixed
- Prevent checking for new version when there is no internet access

## [1.4.1] - 2026-07-23
### Added
- Added Eco/Boost to climate presets

## [1.4.0] - 2026-07-22
### Fixed
- Allow connections to hidden wifi SSID's
- HIGH - LOW period of UART TX pin after boot to wake up the aircon UART port.

## [1.3.19] - 2026-07-15
### Added
- ESP32C6 Support

## [1.3.18] - 2026-07-15
### Fixed
- Allow to use MQTT server domain name

## [1.3.17] - 2026-07-14
### Fixed
- Fixed access point form submition to accept UTF-8 chars.

## [1.3.16] - 2026-06-19
### Added
- Fallback to the AP when reboot reason is PANIC

## [1.3.15] - 2026-06-19
### Added
- Allow ArduinoOTA updates while running in access point mode

## [1.3.14] - 2026-06-16

### Added
- Swing toggles added to climate entity

## [1.3.13] - 2026-06-16

### Fixed
- Fixed MQTT command comparison bug

### Added
- Power-on timeout when powering on with HVAC mode change