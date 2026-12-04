/*
  FujitsuAC - ESP32 libary for controlling FujitsuAC through MQTT
  Copyright (c) 2025 Benas Ragauskas. All rights reserved.
  
  Project home: https://github.com/Benas09/FujitsuAC
*/
#pragma once

#include "NetworkUpdater.h"
#include <esp_ota_ops.h>
#include "esp_flash.h"

#define PARTITION_TABLE_SIZE 0xC00
#define PARTITION_TABLE_SECTOR_SIZE 0x1000

namespace FujitsuAC {

	NetworkUpdater::NetworkUpdater() {}

	void NetworkUpdater::loop() {
		this->setClock();
		this->requestVersion();
	}

	void NetworkUpdater::setClock() {
		if (TimeState::WAITING_INITIALIZATION == _timeState) {
			this->printOtaPartitions();

			timeval tv = {0, 0};
			settimeofday(&tv, nullptr);
			configTime(0, 0, "pool.ntp.org");

			_timeCheckInitiatedAtMillis = millis();
			_timeState = TimeState::INITIATED;

			this->debug("info", "NetworkUpdater: Updating clock");

			return;
		}

		if (TimeState::INITIATED == _timeState) {
			time_t nowSecs = time(nullptr);

			if (nowSecs > 1609459200) {
				_timeState = TimeState::SYNCED;
				_versionCheckerState = VersionCheckerState::TIME_OBTAINED;

				this->debugTime(nowSecs);
				this->debug("info", "NetworkUpdater: Clock updated");

				return;
			}

			if ((millis() - _timeCheckInitiatedAtMillis) >= 10000) {
				this->debug("info", "NetworkUpdater: Terminate updating clock");
				_timeState = TimeState::ERROR;

		        return;
		    }
		}
	}

	void NetworkUpdater::requestVersion() {
		if (VersionCheckerState::WAITING_TIME == _versionCheckerState) {
			return;
		}

		if (millis() - _lastVersionCheckInitiatedAtMillis >= 86400000) {
			// repeat checking
			_versionCheckerState = VersionCheckerState::TIME_OBTAINED;
		}

		if (VersionCheckerState::TIME_OBTAINED == _versionCheckerState) {
			this->debug("info", "NetworkUpdater: Check last version start");

			_lastVersionCheckInitiatedAtMillis = millis();

			// Guard against re-entry with a live client (e.g. the 24h timer
			// firing while a check is still in HTTPS_DOWNLOADING).
			this->closeClient();

			_client = new WiFiClientSecure();
			_client->setCACert(rootCACertificate);

			if (!_client->connect("raw.githubusercontent.com", 443)) {
				this->closeClient();
				
				this->debug("info", "NetworkUpdater: Check last version ERR1");

				_versionCheckerState = VersionCheckerState::ERROR;

			    return;
			}

			_client->print(
			  "GET /Benas09/FujitsuAC/refs/heads/master/library.properties HTTP/1.1\r\n"
			  "Host: raw.githubusercontent.com\r\n"
			  "Connection: close\r\n\r\n"
			);

			if (_client->connected()) {
				this->debug("info", "NetworkUpdater: Check last version connected");
				_versionCheckerState = VersionCheckerState::HTTPS_DOWNLOADING;
			} else {
				this->closeClient();

			    this->debug("info", "NetworkUpdater: Check last version ERR2");
				_versionCheckerState = VersionCheckerState::ERROR;
			}

			return;
		}

		if (VersionCheckerState::HTTPS_DOWNLOADING == _versionCheckerState) {
			if (_client->connected() || _client->available()) {
				if (_client->available()) {
					String line = _client->readStringUntil('\n');

					if (line.startsWith("version=")) {
					    this->closeClient();

					    _versionCheckerState = VersionCheckerState::VERSION_CHECKED;
					    this->onVersionReceivedCallback(line.substring(8).c_str());
					}
				}

				return;
			}

			this->closeClient();

		    this->debug("info", "NetworkUpdater: Check last version ERR3");
			_versionCheckerState = VersionCheckerState::ERROR;

			return;
		}
	}

	void NetworkUpdater::closeClient() {
		if (nullptr == _client) {
			return;
		}

		_client->stop();
		delete _client;
		_client = nullptr;
	}

	void NetworkUpdater::updateFirmware(const char *version) {
		char msg[128];
		snprintf(msg, sizeof(msg), "NetworkUpdater: Starting OTA update: %s", version);

		this->debug("info", msg);
		this->debug("status", "Updating");

		NetworkClientSecure networkClient;
		networkClient.setCACert(rootCACertificate);
		networkClient.setTimeout(12000);

		esp_chip_info_t info;
		esp_chip_info(&info);

		String chip;

		switch (info.model) {
			case CHIP_ESP32:
				chip = "esp32";   
				break;
			case CHIP_ESP32S3:
				chip = "esp32s3";
				break;
			case CHIP_ESP32C3:
				chip = "esp32c3";
				break;
			case CHIP_ESP32C6:
				chip = "esp32c6";
				break;
			default:
				chip = ESP.getChipModel();
				chip.toLowerCase();
				chip.replace("-", "");

				break;
		}

		snprintf(msg, sizeof(msg), "NetworkUpdater: %s", chip.c_str());
		this->debug("info", msg);

		char path[128];

		if (strcmp(version, "latest") == 0) {
			snprintf(path, sizeof(path), "/Benas09/FujitsuAC/refs/heads/bootloader/fw/%s.bin", chip);
		} else {
			snprintf(path, sizeof(path), "/Benas09/FujitsuAC/refs/%s/fw/%s.bin", version, chip);
		}

		t_httpUpdate_return ret = httpUpdate.update(networkClient, "raw.githubusercontent.com", 443, path);

		switch (ret) {
			case HTTP_UPDATE_FAILED: 
				snprintf(msg, sizeof(msg), "NetworkUpdater: Error (%d): %s",
					httpUpdate.getLastError(),
					httpUpdate.getLastErrorString().c_str()
				);

				this->debug("info", msg);
				this->debug("status", msg);
			
				break;
			case HTTP_UPDATE_NO_UPDATES: 
				this->debug("info", "NetworkUpdater: No updates");

				break;
			case HTTP_UPDATE_OK: 
				this->debug("info", "NetworkUpdater: Update OK");

				break;
		}

		this->debug("info", "NetworkUpdater: Finished");
	}

	void NetworkUpdater::debug(const char* name, const char* message) {
        this->debugCallback(name, message);
    }

    void NetworkUpdater::debugTime(time_t nowSecs)
    {
    	struct tm timeinfo;
		localtime_r(&nowSecs, &timeinfo);

    	char timeStr[32];
		strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &timeinfo);

		char msgBuf[128];
		snprintf(msgBuf, sizeof(msgBuf), "NetworkUpdater: Current time: %s", timeStr);

		this->debug("info", msgBuf);
    }

    void NetworkUpdater::updatePartitionTable()
    {
    	const esp_partition_t* running = esp_ota_get_running_partition();

    	//make sure current firmware is running on app0 partition
    	if (0 != strcmp(running->label, "app0")) {
    		this->updateFirmware("latest");

    		return;
    	}

    	esp_chip_info_t info;
		esp_chip_info(&info);

    	String chip;

		switch (info.model) {
			case CHIP_ESP32:
				chip = "esp32";   
				break;
			case CHIP_ESP32S3:
				chip = "esp32s3";
				break;
			case CHIP_ESP32C3:
				chip = "esp32c3";
				break;
			case CHIP_ESP32C6:
				chip = "esp32c6";
				break;
			default:
				return;
		}

    	// Build download URL
		char url[256];

		snprintf(
		    url,
		    sizeof(url),
		    "https://raw.githubusercontent.com/Benas09/FujitsuAC/refs/heads/bootloader/partitions/4mb_no_fs_%s.bin",
		    chip
		);

		this->debug("info", "Downloading partition table");

	    uint8_t* data = (uint8_t*)malloc(PARTITION_TABLE_SIZE);
	    uint8_t* verify = (uint8_t*)malloc(PARTITION_TABLE_SIZE);

	    if (data == nullptr || verify == nullptr) {
	        free(data);
	        free(verify);

	        return;
	    }

    	memset(data, 0xFF, PARTITION_TABLE_SIZE);

	    // Download partition table
	    NetworkClientSecure networkClient;
		networkClient.setCACert(rootCACertificate);
		networkClient.setTimeout(12000);

	    HTTPClient http;
	    http.setTimeout(15000);
	    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

	    if (!http.begin(networkClient, url)) {
	    	this->debug("info", "Partition table: HTTP begin failed");

	        free(data);
	        free(verify);

	        return;
	    }

	    int httpCode = http.GET();

	    if (httpCode != HTTP_CODE_OK) {
	    	this->debug("info", "Partition table: HTTP error");

	        http.end();
	        free(data);
	        free(verify);

	        return;
	    }

	    int contentLength = http.getSize();

	    if (
	    	contentLength <= 0
	    	|| contentLength > PARTITION_TABLE_SIZE
	    	|| contentLength % sizeof(esp_partition_info_t) != 0
    	) {
    		this->debug("info", "Partition table: invalid file size");

	        http.end();
	        free(data);
	        free(verify);

	        return;
	    }

	    NetworkClient* stream = http.getStreamPtr();

	    if (stream == nullptr) {
	        http.end();
	        free(data);
	        free(verify);

	        return;
	    }

	    size_t received = stream->readBytes(data, contentLength);

	    http.end();

	    if (received != (size_t) contentLength) {
	    	this->debug("info", "Partition table: incomplete download");

	        free(data);
	        free(verify);

	        return;
	    }

		this->debug("info", "Partition table: downloaded");

	    // Validate partition table structure and MD5
	    int partitionCount = 0;

	    esp_err_t err = esp_partition_table_verify(
	        (const esp_partition_info_t*)data,
	        true,
	        &partitionCount
	    );

	    if (err != ESP_OK) {
	    	this->debug("info", "Partition table: validation failed");

	        free(data);
	        free(verify);
	        
	        return;
	    }

		this->debug("info", "Erasing old partition table");	

	    err = esp_flash_erase_region(
	        nullptr,
	        ESP_PARTITION_TABLE_OFFSET,
	        PARTITION_TABLE_SECTOR_SIZE
	    );

	    if (err != ESP_OK) {
	    	this->debug("info", "Erasing old partition table");	
	    	this->debug("info", esp_err_to_name(err));
	        
	        free(data);
	        free(verify);

	        return;
	    }

	    this->debug("info", "Writing new partition table");	
	    
	    err = esp_flash_write(
	        nullptr,
	        data,
	        ESP_PARTITION_TABLE_OFFSET,
	        PARTITION_TABLE_SIZE
	    );

	    if (err != ESP_OK) {
	    	this->debug("info", "Partition table: write failed");
	    	this->debug("info", esp_err_to_name(err));
	        
	        free(data);
	        free(verify);

	        return;
	    }

	    err = esp_flash_read(
	        nullptr,
	        verify,
	        ESP_PARTITION_TABLE_OFFSET,
	        PARTITION_TABLE_SIZE
	    );

	    if (err != ESP_OK || memcmp(data, verify, PARTITION_TABLE_SIZE) != 0) {
	        this->debug("info", "Partition table: read-back verification failed");

	        free(data);
	        free(verify);

	        return;
	    }

	    // Validate written partition table again
	    err = esp_partition_table_verify(
	        (const esp_partition_info_t*)verify,
	        true,
	        &partitionCount
	    );

	    free(data);
	    free(verify);

	    if (err != ESP_OK) {
	    	this->debug("info", "Partition table: final validation failed");

	        Serial.println();

	        return;
	    }

		this->debug("info", "Partition table successfully updated");

		ESP.restart();
    }

    void NetworkUpdater::printOtaPartitions()
	{
	    esp_partition_iterator_t it =
	        esp_partition_find(
	            ESP_PARTITION_TYPE_APP,
	            ESP_PARTITION_SUBTYPE_ANY,
	            nullptr
	        );

		char message[128];

	    while (it != nullptr) {
	        const esp_partition_t* partition = esp_partition_get(it);

	        snprintf(message, sizeof(message), 
	        	"%s: address=0x%06X, size=0x%X (%.2f MiB)",
	            partition->label,
	            partition->address,
	            partition->size,
	            partition->size / 1048576.0
            );

	        this->debug("debug", message);

	        it = esp_partition_next(it);
	    }

	    esp_partition_iterator_release(it);

	    const esp_partition_t* running = esp_ota_get_running_partition();

		if (running != nullptr) {
			snprintf(message, sizeof(message), "Running partition: %s", running->label);
	        this->debug("debug", message);

	        snprintf(message, sizeof(message), "Address: 0x%06X", running->address);
	        this->debug("debug", message);

	        snprintf(message, sizeof(message), "Size: %u bytes (%.2f MiB)", running->size, running->size / 1048576.0);
	        this->debug("debug", message);
		}
	}
}