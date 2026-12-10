/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2026 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
*/

#include "AidlServiceUtility.h"

#include <cstdlib>
#include <sys/wait.h>
#include <systemd/sd-bus.h>
#include <binder/IServiceManager.h>

#include "ccec/Util.hpp"

bool AidlServiceUtility::isAidlServiceAvailable(const android::String16 &expectedServiceName)
{
    const std::string serviceName = android::String8(expectedServiceName).string();
    CCEC_LOG(LOG_INFO, "Checking availability for service: %s", serviceName.c_str());

    auto backendTypeIt = mBackendType.find(serviceName);
    if (backendTypeIt != mBackendType.end()) {
        return backendTypeIt->second == BackendType::AIDL;
    }

    if (!mServiceManagerAvailable) {
        mServiceManagerAvailable = isServiceRunning("servicemanager.service");
    }

    CCEC_LOG(LOG_INFO, "ServiceManagerCheck : mServiceManagerAvailable: %s",
        mServiceManagerAvailable ? "true" : "false");

    if (mServiceManagerAvailable) {
        backendTypeIt = mBackendType.emplace(serviceName, BackendType::UNKNOWN).first;
        const android::sp<android::IServiceManager> serviceManager = android::defaultServiceManager();
        const bool available = serviceManager != nullptr && serviceManager->checkService(expectedServiceName) != nullptr;
        backendTypeIt->second = available ? BackendType::AIDL : BackendType::LEGACY;
        CCEC_LOG(LOG_INFO, "Service %s availability: %s", serviceName.c_str(), available ? "true" : "false");
        return available;
    }
    return false;
}

AidlServiceUtility& AidlServiceUtility::getInstance() {
    static AidlServiceUtility instance;
    return instance;
}

bool AidlServiceUtility::isServiceRunning(const std::string& serviceName) {
    sd_bus* bus = nullptr;
    sd_bus_error error = SD_BUS_ERROR_NULL;
    char* state = nullptr;
    bool isRunning = false;

    // 1. Connect to the system bus
    if (sd_bus_open_system(&bus) < 0) {
        CCEC_LOG(LOG_ERROR, "Failed to connect to system bus");
        return false;
    }

    // 2. Get the D-Bus object path for the unit (e.g., "servicemanager.service")
    sd_bus_message* reply = nullptr;
    int r = sd_bus_call_method(
        bus,
        "org.freedesktop.systemd1",           // service
        "/org/freedesktop/systemd1",          // object path
        "org.freedesktop.systemd1.Manager",   // interface
        "GetUnit",                            // method
        &error,
        &reply,
        "s",
        serviceName.c_str()
    );

    if (r >= 0) {
        const char* unitPath = nullptr;
        if (sd_bus_message_read(reply, "o", &unitPath) >= 0) {
            // 3. Read the "ActiveState" property of that unit
            r = sd_bus_get_property_string(
                bus,
                "org.freedesktop.systemd1",
                unitPath,
                "org.freedesktop.systemd1.Unit",
                "ActiveState",
                &error,
                &state
            );

            if (r >= 0 && state != nullptr) {
                isRunning = (std::string(state) == "active");
                free(state);
            }
        }
    }

    // Cleanup
    sd_bus_error_free(&error);
    sd_bus_message_unref(reply);
    sd_bus_unref(bus);

    CCEC_LOG(LOG_INFO, "Service %s running status: %s", serviceName.c_str(), isRunning ? "true" : "false");
    return isRunning;
}
