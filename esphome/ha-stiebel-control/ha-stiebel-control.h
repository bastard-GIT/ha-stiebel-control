/*
 *
 *  Copyright (C) 2023 Bastian Stahmer (bastian@stahmer.net)
 *  This program is part of the ESPHome / Home Assistant Program "ha-stiebel-control"
 *  and is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU Lesser General Public License as published by
 *  the Free Software Foundation version 3 of the License.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU Lesser General Public License for more details.
 *
 *  You should have received a copy of the GNU Lesser General Public License
 *  along with this program. If not, see http://www.gnu.org/licenses/ .
 */

#if !defined(ha_stiebel_control_H)
#define ha_stiebel_control_H

// ============================================================================
// MODULES (#109)
// ============================================================================
// This header holds only the CAN entry points: processAndUpdate() for every received
// frame and updateSensor(), which publishes a decoded value and hands it to the module
// that derives something from it. Everything else lives in its own header; see
// docs/ARCHITECTURE.md for the include order.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "ElsterTable.h"
#include "KElsterTable.h"
#include "config.h"
#include "model_profile.h"
#include "language_select.h"
#include "can_members.h"   // CanMember, CanMembers[], CanMemberType, SignalRequest
#include "wpl9_observed_counters.h"
#include "signal_route.h"
#include "mqtt_publish.h"
#include "can_io.h"
#include "can_debug.h"
#include "paced_writes.h"
#include "discovery.h"
#include "bus_scan.h"
#include "can_raw.h"
#include "request_manager.h"
#include "calculated.h"
#include "energy.h"
#include "writables.h"
#include "sg_ready_io.h"
#include "time_programs.h"
#include "set_commands.h"
#include "fault_list.h"
#include "republish.h"
#include "wpm_display_counters.h"

// ============================================================================
// COMPILE-TIME STRING HASHING FOR FAST SIGNAL DISPATCH
// ============================================================================

// Compile-time DJB2 hash function (constexpr for C++11 compatibility). The runtime version is
// elsterNameHash() in signal_route.h; a test checks that both agree.
constexpr uint32_t hash_impl(const char* str, uint32_t hash = 5381) {
    return (*str == '\0') ? hash : hash_impl(str + 1, ((hash << 5) + hash) + static_cast<uint32_t>(*str));
}

constexpr uint32_t hash(const char* str) {
    return hash_impl(str);
}

// Pre-computed compile-time hashes for all monitored signals
constexpr uint32_t HASH_JAHR = hash("JAHR");
constexpr uint32_t HASH_MONAT = hash("MONAT");
constexpr uint32_t HASH_TAG = hash("TAG");
constexpr uint32_t HASH_STUNDE = hash("STUNDE");
constexpr uint32_t HASH_MINUTE = hash("MINUTE");
constexpr uint32_t HASH_SEKUNDE = hash("SEKUNDE");
constexpr uint32_t HASH_WPVORLAUFIST = hash("WPVORLAUFIST");
constexpr uint32_t HASH_RUECKLAUFISTTEMP = hash("RUECKLAUFISTTEMP");
constexpr uint32_t HASH_VERDICHTER = hash("VERDICHTER");
constexpr uint32_t HASH_PUMPENSTATUS = hash("PUMPENSTATUS");
constexpr uint32_t HASH_BETRIEBS_STATUS = hash("BETRIEBS_STATUS");
#if defined(HA_CONTROLLER_WPLA)
constexpr uint32_t HASH_STATUS_WPLA = hash("STATUS_WPLA");
constexpr uint32_t HASH_STARTS_VERDICHTER_H = hash("STARTS_VERDICHTER_H");
constexpr uint32_t HASH_STARTS_VERDICHTER_L = hash("STARTS_VERDICHTER_L");
constexpr uint32_t HASH_WP_STATUS_4EDA = hash("WAERMEPUMPEN_STATUS_WPLA");
constexpr uint32_t HASH_WW_SOLLTEMPERATUR = hash("WW_SOLLTEMPERATUR");
constexpr uint32_t HASH_WW_LEG_SOLLTEMPERATUR = hash("WW_LEG_SOLLTEMPERATUR");
constexpr uint32_t HASH_WW_ECO_TEMPERATUR = hash("WW_ECO_TEMPERATUR");
constexpr uint32_t HASH_ANTILEGIONELLEN_PROGRAMM_4F29 = hash("ANTILEGIONELLEN_PROGRAMM_4F29");
#endif
constexpr uint32_t HASH_EINSTELL_SPEICHERSOLLTEMP = hash(HA_NAME_DHW_SET);
constexpr uint32_t HASH_RAUMSOLLTEMP_I = hash("RAUMSOLLTEMP_I");
constexpr uint32_t HASH_ZEITDAUER_LETZTE_ABTAUUNG = hash("ZEITDAUER_LETZTE_ABTAUUNG");
constexpr uint32_t HASH_FEHLERMELDUNG = hash("FEHLERMELDUNG");
constexpr uint32_t HASH_EVU_SPERRE_AKTIV = hash("EVU_SPERRE_AKTIV");
constexpr uint32_t HASH_FERNBEDIENUNGSZUORDNUNG = hash("FERNBEDIENUNGSZUORDNUNG");
constexpr uint32_t HASH_SOMMERBETRIEB = hash("SOMMERBETRIEB");
constexpr uint32_t HASH_SW_AUSSENTEMP = hash("SW_AUSSENTEMP");
constexpr uint32_t HASH_GEBAEUDEART = hash("GEBAEUDEART");
constexpr uint32_t HASH_AUSSENTEMP = hash("AUSSENTEMP");
constexpr uint32_t HASH_KESSELSOLLTEMP = hash("KESSELSOLLTEMP");
constexpr uint32_t HASH_EL_AUFNAHMELEISTUNG_HEIZ = hash("EL_AUFNAHMELEISTUNG_HEIZ_SUM_MWH");
constexpr uint32_t HASH_EL_AUFNAHMELEISTUNG_WW = hash("EL_AUFNAHMELEISTUNG_WW_SUM_MWH");
constexpr uint32_t HASH_WAERMEERTRAG_2WE_WW = hash("WAERMEERTRAG_2WE_WW_SUM_MWH");
constexpr uint32_t HASH_WAERMEERTRAG_2WE_HEIZ = hash("WAERMEERTRAG_2WE_HEIZ_SUM_MWH");
constexpr uint32_t HASH_WAERMEERTRAG_WW = hash("WAERMEERTRAG_WW_SUM_MWH");
constexpr uint32_t HASH_WAERMEERTRAG_HEIZ = hash("WAERMEERTRAG_HEIZ_SUM_MWH");
constexpr uint32_t HASH_EL_AUFNAHMELEISTUNG_HEIZ_KWH = hash("EL_AUFNAHMELEISTUNG_HEIZ_SUM_KWH");
constexpr uint32_t HASH_EL_AUFNAHMELEISTUNG_WW_KWH = hash("EL_AUFNAHMELEISTUNG_WW_SUM_KWH");
constexpr uint32_t HASH_WAERMEERTRAG_HEIZ_KWH = hash("WAERMEERTRAG_HEIZ_SUM_KWH");
constexpr uint32_t HASH_WAERMEERTRAG_WW_KWH = hash("WAERMEERTRAG_WW_SUM_KWH");
constexpr uint32_t HASH_EL_AUFNAHMELEISTUNG_HEIZ_TAG_WH = hash("EL_AUFNAHMELEISTUNG_HEIZ_TAG_WH");
constexpr uint32_t HASH_EL_AUFNAHMELEISTUNG_WW_TAG_WH = hash("EL_AUFNAHMELEISTUNG_WW_TAG_WH");
constexpr uint32_t HASH_EL_AUFNAHMELEISTUNG_HEIZ_TAG_KWH = hash("EL_AUFNAHMELEISTUNG_HEIZ_TAG_KWH");
constexpr uint32_t HASH_EL_AUFNAHMELEISTUNG_WW_TAG_KWH = hash("EL_AUFNAHMELEISTUNG_WW_TAG_KWH");
constexpr uint32_t HASH_WAERMEERTRAG_HEIZ_TAG_WH = hash("WAERMEERTRAG_HEIZ_TAG_WH");
constexpr uint32_t HASH_WAERMEERTRAG_HEIZ_TAG_KWH = hash("WAERMEERTRAG_HEIZ_TAG_KWH");
constexpr uint32_t HASH_WAERMEERTRAG_WW_TAG_WH = hash("WAERMEERTRAG_WW_TAG_WH");
constexpr uint32_t HASH_WAERMEERTRAG_WW_TAG_KWH = hash("WAERMEERTRAG_WW_TAG_KWH");

// WPL13E: the WPMW II polls the IWS runtime block itself, so these answers appear
// on the bus although we don't request them. Single-compressor unit without
// cooling: compressor 1 and cooling counters are only 0 / -255 (HA history).
// (The former "MANAGER x = 0.0" copies were read requests, filtered in processAndUpdate.)
static bool isIgnoredOnWpl13e(const char* name) {
    if (!kModel.ignoreUnusedIwsRuntime) return false;
    return strncmp(name, "LZ_VERD_", 8) == 0 && (strstr(name, "VERD_1") || strstr(name, "KUEHL"));
}

#if defined(HA_CONTROLLER_WPLA)
#include "status_bits.h"
#endif

// Synthetic VERDICHTER value for a running compressor (TTL 33, kModel.compressorFromKessel):
// above the > 2 (compressor_active) and > 1.5 (betriebsstatus) thresholds that the
// VERDICHTER-based models use (#83).
static constexpr float COMPRESSOR_ON_VALUE = 3.0f;

// Heat pump's own sensors (IWS) for Delta T: HEIZMODUL (0x500) or, on models that read the heat pump
// circuit from the CAN-B heating module, HEIZMODUL_WPL (0x514, WPUMPE on the WPL-A 07).
static bool isIwsMember(const CanMember &cm)
{
    return strcmp(cm.Name, "HEIZMODUL") == 0 || strcmp(cm.Name, CanMembers[cm_heizmodul_wpl].Name) == 0;
}

void updateSensor(const CanMember &cm, const ElsterIndex *ei, const std::string &value)
{
    // Skip empty values
    if (value.empty()) {
        return;
    }
    pacedWriteNoteValue(cm, ei, value);
    if (isWpmw2Model() && timeProgramUpdate(cm, ei->Name, value)) return;   // shown as one text per day
    if (isIgnoredOnWpl13e(ei->Name)) return;
    if (isWpmw2Model() && strcmp(cm.Name, "HEIZMODUL") == 0) lastHeizmodulFrameMs = millis();
    // Bool fields carrying other bits decode to "?"; HA rejects that payload for a
    // binary sensor (log warning per poll) and keeps the last state anyway. Seen on
    // WPL13E: ABTAUUNGAKTIV = 0x0200 while the compressor runs (no defrost).
    if (value == "?" && (ei->Type == et_bool || ei->Type == et_little_bool)) return;

    // Per frame: no std::string temporaries. The name hash drives the member/signal
    // key (discovery, back-off) and the dispatch switch below.
    const char* signalName = ei->Name;
    const uint32_t signalHash = elsterNameHash(signalName);
    const uint64_t key = signalKey(cm, signalHash);

    // -255 = the device does not provide this value: count it for the poll
    // back-off and create no HA entity until a real value has been seen.
    if (value == "-255") {
        if (kModel.wpmDisplayCounters) handleWpmDisplayCounter(cm, ei, value);
        uint8_t& streak = invalidStreak[key];
        if (streak < 255) streak++;
        if (streak >= 3) {
            ESP_LOGD("BACKOFF", "%s_%s streak=%u", cm.Name, signalName, streak);
        }
#if defined(HA_CONTROLLER_WPLA)
        // WPL-A: -255 is never published, only counted for the back-off (as the running firmware)
        return;
#else
        if (discoveredSignals.find(key) == discoveredSignals.end()) return;
        // A counter must not drop to -255: HA reads a drop of a total_increasing sensor as a
        // meter reset and adds the next real value to its sum again. Keep the last state.
        if (strcmp(signalStateClass(ei), "total_increasing") == 0) return;
#endif
    } else if (!invalidStreak.empty()) {
        invalidStreak.erase(key);
    }

#if defined(HA_CONTROLLER_WPLA)
    // Sentinels are not published: "AUS" = parameter off (published only for AUS-capable signals),
    // "?"/"--"/"-32768" = undecodable.
    if ((value == "AUS" && !isAusCapable(signalName)) || value == "?" || value == "--" || value == "-32768") {
        ESP_LOGD("SENTINEL", "%s_%s = %s, not published", cm.Name, signalName, value.c_str());
        return;
    }
#endif
    if (kModel.wpmDisplayCounters && !handleWpmDisplayCounter(cm, ei, value)) return;

    // Invert boolean logic for EVU_SPERRE_AKTIV signal
    // CAN: 1 = lock inactive (off), 0 = lock active (on)
    // MQTT: "off" = lock inactive, "on" = lock active
    const char* publishValue = value.c_str();
    if (signalHash == HASH_EVU_SPERRE_AKTIV && strcmp(signalName, "EVU_SPERRE_AKTIV") == 0) {
        if (value == "on") {
            publishValue = "off";
        } else if (value == "off") {
            publishValue = "on";
        }
    }
    
#if defined(HA_CONTROLLER_WPLA)
    // AUS-capable signals: publish the numeric value with a unit, or the text "AUS".
    // ausValue lives at function scope because publishValue points into it.
    std::string ausValue;
    if (isAusCapable(signalName) && value != "AUS") {
        ausValue = value + " °C";
        publishValue = ausValue.c_str();
    }
#endif

#if defined(HA_CONTROLLER_WPLA)
    // Hidden signals (inputs of a calculated sensor) get neither discovery nor state
    const bool hidden = isHiddenSignal(signalName);
#else
    const bool hidden = false;
#endif
    // Check if discovery is needed: mark as discovered and publish discovery immediately
    if (!hidden && discoveredSignals.find(key) == discoveredSignals.end()) {
        discoveredSignals.emplace(key, DiscoveredSignal{&cm, ei});
        publishMqttDiscovery(cm, ei);
    }
    
    // Publish state (on change / heartbeat)
    if (!hidden) publishMqttState(cm, ei, publishValue);
    
    // FE 7 assignment changed: the room temperature moves to the other circuit's climate
    if (signalHash == HASH_FERNBEDIENUNGSZUORDNUNG && isWpmw2Model() && strcmp(cm.Name, "MANAGER") == 0) {
        const long circuit = strtol(value.c_str(), nullptr, 10);
        const uint8_t next = (circuit == 1 || circuit == 2) ? static_cast<uint8_t>(circuit) : 0;
        if (next != remoteControlCircuit) {
            remoteControlCircuit = next;
            publishClimateDiscoveries();
        }
    }

    // Fast signal dispatch using compile-time hash (O(1) switch/jump table)
    
    switch (signalHash) {
        case HASH_JAHR: {
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0') {
                lastJahr = static_cast<int>(intValue);
                // ESP_LOGD("CALC", "Updated JAHR: %d", lastJahr);
            }
            break;
        }
        
        case HASH_MONAT: {
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0') {
                lastMonat = static_cast<int>(intValue);
                // ESP_LOGD("CALC", "Updated MONAT: %d", lastMonat);
            }
            break;
        }
        
        case HASH_TAG: {
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0') {
                lastTag = static_cast<int>(intValue);
                // ESP_LOGD("CALC", "Updated TAG: %d", lastTag);
                publishDate();
            }
            break;
        }
        
        case HASH_STUNDE: {
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0') {
                lastStunde = static_cast<int>(intValue);
                // ESP_LOGD("CALC", "Updated STUNDE: %d", lastStunde);
            }
            break;
        }
        
        case HASH_MINUTE: {
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0') {
                lastMinute = static_cast<int>(intValue);
                // ESP_LOGD("CALC", "Updated MINUTE: %d", lastMinute);
                publishTime();
            }
            break;
        }
        
        case HASH_SEKUNDE: {
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0') {
                lastSekunde = static_cast<int>(intValue);
                // ESP_LOGD("CALC", "Updated SEKUNDE: %d", lastSekunde);
            }
            break;
        }
        
        case HASH_WPVORLAUFIST: {
            char* endPtr;
            float floatValue = strtof(value.c_str(), &endPtr);
            if (endPtr != value.c_str() && *endPtr == '\0') {
                // Delta T: only the heat pump's own sensors (IWS); other members are not mixed in
                if (isIwsMember(cm)) lastWpVorlaufIst = floatValue;
                else if (strcmp(cm.Name, "KESSEL") == 0) lastWpVorlaufKessel = floatValue;
                // Delta T will be calculated and published by scheduler
            } else {
                ESP_LOGW("CALC", "Failed to parse WPVORLAUFIST value: %s", value.c_str());
            }
            break;
        }
        
        case HASH_RUECKLAUFISTTEMP: {
            char* endPtr;
            float floatValue = strtof(value.c_str(), &endPtr);
            if (endPtr != value.c_str() && *endPtr == '\0') {
                if (isIwsMember(cm)) lastRuecklaufIstTemp = floatValue;
                if (strcmp(cm.Name, "KESSEL") == 0) lastKesselRuecklaufIst = floatValue;
                // Delta T will be calculated and published by scheduler
            } else {
                ESP_LOGW("CALC", "Failed to parse RUECKLAUFISTTEMP value: %s", value.c_str());
            }
            break;
        }
        
        case HASH_KESSELSOLLTEMP: {
            char* endPtr;
            float floatValue = strtof(value.c_str(), &endPtr);
            if (strcmp(cm.Name, "KESSEL") == 0 && endPtr != value.c_str() && *endPtr == '\0') {
                lastKesselSollTemp = floatValue;
            }
            break;
        }

        case HASH_SOMMERBETRIEB:
            summer.automatic = (value == "on") ? 1 : (value == "off") ? 0 : -1;
            publishSummerState();
            break;

        case HASH_SW_AUSSENTEMP: {   // threshold, display parameter 10 AUSSENTEMP
            float v = strtof(value.c_str(), nullptr);
            if (v >= 5.0f && v <= 35.0f) { summer.threshold = v; publishSummerState(); }
            break;
        }

        case HASH_GEBAEUDEART: {
            int v = atoi(value.c_str());
            if (v >= 1 && v <= 3) summer.buildingType = v;
            break;
        }

        case HASH_AUSSENTEMP:
            if (strcmp(cm.Name, "KESSEL") == 0 && value != "-255")
                updateSummerOutsideTemp(strtof(value.c_str(), nullptr), millis());
            break;

        case HASH_FEHLERMELDUNG: {
            char topic[96], buf[192];
            snprintf(topic, sizeof(topic), HA_TOPIC_ROOT "/%s/FEHLERMELDUNG/attributes", cm.Name);
            snprintf(buf, sizeof(buf), "{\"abhilfe\":\"%s\"}", faultRemedy(value));
            mqttPublish(topic, buf, strlen(buf));
            break;
        }

        case HASH_ZEITDAUER_LETZTE_ABTAUUNG:
            // The IWS resets the last defrost duration to 0 when a defrost starts and
            // writes the new duration when it ends, so 0 marks a running defrost (#48).
            // ABTAUUNGAKTIV stayed off through three defrosts on a WPL13E.
            // On WPL-A abtauung_laeuft comes from STATUS_WPLA bit 9 (status_bits.h): ZEITDAUER
            // reads 1 min after a defrost, not 0.
            // TTL 33 answers a placeholder here, BETRIEBS_STATUS decides (#136).
#if !defined(HA_CONTROLLER_WPLA)
            if (!kModel.defrostFromKessel && strcmp(cm.Name, "HEIZMODUL") == 0 && value != "-255") {
                publishCalculatedSensorDiscovery(calculatedSensors[CALC_IDX_ABTAUUNG_LAEUFT], false);
                publishCalculatedState(calculatedSensors[CALC_IDX_ABTAUUNG_LAEUFT].stateTopic,
                                       atoi(value.c_str()) == 0 ? "on" : "off");
            }
#endif
            break;

        case HASH_EINSTELL_SPEICHERSOLLTEMP:
        case HASH_RAUMSOLLTEMP_I: {
            SignalRoute route = {cm_manager, cm_manager, cm_manager};
            if (kModel.canBDhwRoutes)
                route = resolveSignalRoute(ei->Index, cm_manager);
            if (CanMembers[route.readMember].CanId != cm.CanId) break;
            char* endPtr;
            const float v = strtof(value.c_str(), &endPtr);
            if (endPtr == value.c_str() || *endPtr != '\0' || v < -50.0f) break;
            if (strcmp(signalName, HA_NAME_DHW_SET) == 0) {
                lastSgDhwSetpoint = v;
#if defined(HA_CONTROLLER_WPLA)
                noteWwKomfort(v);  // route check above: frame is from KESSEL_CANB (0x201)
#endif
            } else if (strcmp(signalName, "RAUMSOLLTEMP_I") == 0) lastSgRoomSetpoint = v;
            break;
        }

        case HASH_PUMPENSTATUS:
            if (strcmp(cm.Name, "KESSEL") == 0 && value != "-255") lastPumpenstatus = atoi(value.c_str());
#if defined(HA_CONTROLLER_WPLA)
            // WPL-A: bit field as text (A: any member, sentinels never reach here)
            if (value != "-255" && value != "-32768") {
                char* endPtr;
                long intValue = strtol(value.c_str(), &endPtr, 10);
                if (endPtr != value.c_str() && *endPtr == '\0' && intValue >= -32768 && intValue <= 32767) {
                    publishPumpenstatus(intValue & 0xFFFF);  // et_default prints signed
                } else {
                    ESP_LOGW("CALC", "Invalid PUMPENSTATUS value: %s", value.c_str());
                }
            }
#endif
            break;

        case HASH_BETRIEBS_STATUS: {
#if defined(HA_CONTROLLER_WPLA)
            // WPL-A: bit field as text (no compressor source, see compressorFromKessel)
            if (value != "-255" && value != "-32768") {
                char* endPtrW;
                const long intValueW = strtol(value.c_str(), &endPtrW, 10);
                if (endPtrW != value.c_str() && *endPtrW == '\0' && intValueW >= 0 && intValueW <= 0xFFFF) {
                    publishBetriebsstatus(intValueW);
                } else {
                    ESP_LOGW("CALC", "Invalid %s value: %s", signalName, value.c_str());
                }
            }
#endif
            // TTL 33 (compressorFromKessel): bit 0x0001 / 0x0002 = compressor 1 / 2 running (#131).
            // WP_PUMPENSTATUS is no source: 0x0200 / 0x0300 while running, other bits at rest.
            // TTL 33 (defrostFromKessel): bit 0x0040 is set during a defrost (#136).
            // et_default decodes as signed short, so bit 15 gives a negative number.
            if (!kModel.compressorFromKessel && !kModel.defrostFromKessel) break;
            if (strcmp(cm.Name, "KESSEL") != 0 || value == "-255") break;
            char* endPtr;
            const long raw = strtol(value.c_str(), &endPtr, 10);
            if (endPtr == value.c_str() || *endPtr != '\0' || raw < -32768 || raw > 0xFFFF) break;
            const unsigned long bits = static_cast<unsigned long>(raw) & 0xFFFFUL;
            if (kModel.compressorFromKessel)
                lastVerdichterValue = (bits & 0x3UL) ? COMPRESSOR_ON_VALUE : 0.0f;
            if (kModel.defrostFromKessel) {
                publishCalculatedSensorDiscovery(calculatedSensors[CALC_IDX_ABTAUUNG_LAEUFT], false);
                publishCalculatedState(calculatedSensors[CALC_IDX_ABTAUUNG_LAEUFT].stateTopic,
                                       (bits & 0x40UL) ? "on" : "off");
            }
            break;
        }

        case HASH_VERDICHTER: {
            if (kModel.compressorFromKessel) break;   // placeholders, see BETRIEBS_STATUS
            char* endPtr;
            float floatValue = strtof(value.c_str(), &endPtr);
            if (endPtr != value.c_str() && *endPtr == '\0') {
                lastVerdichterValue = floatValue;
                // Compressor state will be calculated and published by scheduler
#if defined(HA_CONTROLLER_WPLA)
                // WPL-A: status word as text, only for plain integers 0..0xFFFF
                if (floatValue >= 0.0f && floatValue <= 65535.0f && floatValue == (float)(long)floatValue) {
                    publishVerdichterStatus((long)floatValue);
                }
#endif
            } else {
                ESP_LOGW("CALC", "Failed to parse VERDICHTER value: %s", value.c_str());
            }
            break;
        }
        
#if defined(HA_CONTROLLER_WPLA)
        case HASH_STATUS_WPLA: {
            if (value == "-255" || value == "-32768") break;
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0' && intValue >= 0 && intValue <= 0xFFFF) {
                publishStatusWpla(intValue);
            } else {
                ESP_LOGW("CALC", "Invalid %s value: %s", signalName, value.c_str());
            }
            break;
        }

        case HASH_WP_STATUS_4EDA: {
            if (value == "-255") break;
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0' && intValue >= -32768 && intValue <= 65535) {
                publishWpStatus4eda(intValue & 0xFFFF);  // et_default prints signed
            }
            break;
        }

        case HASH_STARTS_VERDICHTER_H: {
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0' && intValue >= 0) {
                startsHigh = intValue;
                startsHighValid = true;
                publishCompressorStartsIfChanged();
            } else {
                ESP_LOGW("CALC", "Invalid STARTS_VERDICHTER_H value: %s", value.c_str());
            }
            break;
        }

        case HASH_STARTS_VERDICHTER_L: {
            char* endPtr;
            long intValue = strtol(value.c_str(), &endPtr, 10);
            if (endPtr != value.c_str() && *endPtr == '\0' && intValue >= 0 && intValue <= 999) {
                startsLow = intValue;
                startsLowValid = true;
                publishCompressorStartsIfChanged();
            } else {
                ESP_LOGW("CALC", "Invalid STARTS_VERDICHTER_L value: %s", value.c_str());
            }
            break;
        }

        // WPL-A 07: anti-legionella run (status_bits.h, noteWwSoll)
        case HASH_WW_SOLLTEMPERATUR:
        case HASH_WW_ECO_TEMPERATUR:
        case HASH_WW_LEG_SOLLTEMPERATUR: {
            if (value == "-255" || value == "-32768") break;
            char* endPtr;
            const float v = strtof(value.c_str(), &endPtr);
            if (endPtr == value.c_str() || *endPtr != '\0') break;
            if (signalHash == HASH_WW_LEG_SOLLTEMPERATUR) {
                if (strcmp(cm.Name, "KESSEL") == 0) noteWwLegSoll(v);
            } else if (strcmp(cm.Name, CanMembers[cm_kessel_canb].Name) == 0) {
                if (signalHash == HASH_WW_SOLLTEMPERATUR) noteWwSoll(v);
                else noteWwEco(v);
            }
            break;
        }

        // WPL-A 07: anti-legionella program, MANAGER = start time, KESSEL = weekday mask (status_bits.h)
        case HASH_ANTILEGIONELLEN_PROGRAMM_4F29: {
            if (value == "-255" || value == "-32768") break;
            char* endPtr;
            const long v = strtol(value.c_str(), &endPtr, 10);
            if (endPtr == value.c_str() || *endPtr != '\0') break;
            if (strcmp(cm.Name, "MANAGER") == 0) publishAntilegionellenStartzeit(v);
            else if (strcmp(cm.Name, "KESSEL") == 0) publishAntilegionellenTage(v);
            break;
        }
#endif

        // WPL-A 07: energy and COP come from energy_counters.h
#if !defined(HA_CONTROLLER_WPLA) || defined(HA_HAS_WPM_DISPLAY_COUNTERS)

        case hash("WAERMEERTRAG_2WE_WW_SUM_KWH"):
        case hash("WAERMEERTRAG_2WE_HEIZ_SUM_KWH"):
            if (kModel.wpmDisplayCounters) storeWpmDisplayEnergy(cm, signalName, value);
            break;
        case HASH_EL_AUFNAHMELEISTUNG_HEIZ:
        case HASH_EL_AUFNAHMELEISTUNG_WW:
        case HASH_WAERMEERTRAG_2WE_WW:
        case HASH_WAERMEERTRAG_2WE_HEIZ:
        case HASH_WAERMEERTRAG_WW:
        case HASH_WAERMEERTRAG_HEIZ:
        case HASH_EL_AUFNAHMELEISTUNG_HEIZ_KWH:
        case HASH_EL_AUFNAHMELEISTUNG_WW_KWH:
        case HASH_WAERMEERTRAG_HEIZ_KWH:
        case HASH_WAERMEERTRAG_WW_KWH:
        case HASH_EL_AUFNAHMELEISTUNG_HEIZ_TAG_WH:
        case HASH_EL_AUFNAHMELEISTUNG_WW_TAG_WH:
        case HASH_EL_AUFNAHMELEISTUNG_HEIZ_TAG_KWH:
        case HASH_EL_AUFNAHMELEISTUNG_WW_TAG_KWH:
        case HASH_WAERMEERTRAG_HEIZ_TAG_WH:
        case HASH_WAERMEERTRAG_HEIZ_TAG_KWH:
        case HASH_WAERMEERTRAG_WW_TAG_WH:
        case HASH_WAERMEERTRAG_WW_TAG_KWH:
            if (kModel.wpmDisplayCounters) {
                storeWpmDisplayEnergy(cm, signalName, value);
                break;
            }
            storeCOPEnergyValue(signalName, value);
            storeCOPEnergyValueMember(cm.Name, signalName, value);
            updateCOPCalculations();
            break;
#endif
        
        default:
            // Signal not monitored for calculated sensors - no action needed
            break;
    }
}

#if defined(HA_CONTROLLER_WPLA)
// Energy counters and COP of the WPL-A 07 (own sequential reads, see energy_counters.h)
#include "energy_counters.h"
#endif

// Heat pump restart counter (wp_restart.h): empty stubs on the other models
#include "wp_restart.h"

void processAndUpdate(uint32_t can_id, const std::vector<uint8_t> &msg)
{
    // Raw frame stream (can_debug.h): every frame, before the filters below
    notifyCanRx(can_id, msg);
    // processCanMessage() leaves the member unset for short frames
    if (msg.size() < 7) return;
    // Restart detection runs before the type filter: the 0xFE round is a type-6 frame.
    // Frames from the ESP itself (0x680) do not count as bus activity.
    wpRestartOnFrame(can_id, msg);
    // Elster telegram type = low nibble of byte 0 (0 write, 1 read request, 2 response).
    // A read request carries no value: decoding it attributed a fake 0 to the
    // requesting node (e.g. the WPMW II polling the IWS -> "MANAGER VERDICHTER 0.0").
#if defined(HA_CONTROLLER_WPLA)
    // WPL-A 07 as the running firmware: only frames that carry a real value pass: write (0),
    // response (2), write-ack (4), write-respond (5). Read requests (1), ack (3) and system
    // frames (6/7) carry value=0 placeholders that would be misdecoded as readings.
    {
        const uint8_t msgTypeId = msg[0] & 0x0F;
        if (msgTypeId != 0 && msgTypeId != 2 && msgTypeId != 4 && msgTypeId != 5) return;
    }
#else
    if ((msg[0] & 0x0F) == 1) return;
#endif
    // Bus analysis answers (can_raw.h: raw read/write, then bus_scan.h) are consumed before the normal decoding
    if (handleBusAnalysisFrame(can_id, msg)) return;
#if defined(HA_CONTROLLER_WPLA) && !defined(HA_HAS_WPM_DISPLAY_COUNTERS)
    // Energy registers 0x091a-0x0931 are handled only by energy_counters.h
    // (combined MWh+kWh values); no separate entities per register part.
    if (energy::on_frame(can_id, msg))
    {
        return;
    }
#endif
    // Limit answers (switch byte 0xF8/0xF9) carry no current value and use the long layout,
    // so they must not go through the short-form decoding below (#79)
    if (handleLimitAnswer(can_id, msg)) return;

    std::string value;
    const CanMember *cm = nullptr;
    const ElsterIndex *ei = processCanMessage(msg, can_id, value, &cm);

    // Skip nodes that are not mapped in CanMembers and only broadcast
    // placeholder/unknown values (e.g. WPM3 display FES 0x100, mixer module 2
    // 0x601, redundant DHW duplicates). They fall back to the OTHER member.
    // WPL-A 07: the running firmware publishes these frames as heatingpump/OTHER/...
    // (relay and stepper motor signals of an unmapped node), so they are kept there.
#if !defined(HA_CONTROLLER_WPLA)
    if (cm->CanId == 0x000)
    {
        return;
    }
#endif

    // FES (0x100) is a CAN member only for the WPL-A 07. For all other models its
    // frames are still dropped as before (it used to fall back to OTHER above).
#if !defined(HA_CONTROLLER_WPLA)
    if (cm->CanId == 0x100)
    {
        return;
    }
#endif

    if (handleFaultListFrame(*cm, msg)) return;

    // Skip permanently blacklisted signals (flag of the decoded row, no name lookup)
    if (ei->isBlacklisted)
    {
        return; // Reject before lookup, parsing, formatting, logging
    }

    updateSensor(*cm, ei, value);
    return;
}

#endif // ha_stiebel_control_H

