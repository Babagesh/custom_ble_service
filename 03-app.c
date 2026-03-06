/***************************************************************************//**
 * @file
 * @brief Core application logic.
 *******************************************************************************
 * # License
 * <b>Copyright 2021 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * SPDX-License-Identifier: Zlib
 *
 * The licensor of this software is Silicon Laboratories Inc.
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 ******************************************************************************/

/*
 * UUIDS:
 * - Knight Service: 0xFD00
 * - ButtonCounter:  0xFD01
 * - MyData1:        0xFD02
 * - MyData2:        0xFD03
 * Wrote zero and pressed button 9 times
 */

#include "app_assert.h"
#include "app_log.h"
#include "sl_bt_api.h"
#include "gatt_db.h"
#include "app.h"
#include "sl_main_init.h"
#include "sl_simple_button_instances.h"
#include "sl_simple_led_instances.h"

// The advertising set handle allocated from Bluetooth stack.
static uint8_t advertising_set_handle = 0xff;
// Updates the Report Button characteristic.
static sl_status_t update_report_button_characteristic(void);
// Sends notification of the Report Button characteristic.
static sl_status_t send_report_button_notification(void);

/******************************************************************************
 * Application Init.
 *****************************************************************************/
void app_init(void)
{
  // Make sure there will be no button events before the boot event.
  sl_button_disable(SL_SIMPLE_BUTTON_INSTANCE(0));

  /////////////////////////////////////////////////////////////////////////////
  // Put your additional application init code here!                         //
  // This is called once during start-up.                                    //
  /////////////////////////////////////////////////////////////////////////////
}

/******************************************************************************
 * Application Process Action.
 *****************************************************************************/
void app_process_action(void)
{
  // Check if there was a report button interaction.
  if (app_get_button_state()) {
    sl_status_t sc;
    uint8_t btn_state = sl_button_get_state(SL_SIMPLE_BUTTON_INSTANCE(0));
    if(btn_state == SL_SIMPLE_BUTTON_PRESSED)
      {
        uint16_t count = 0;
        size_t length;

        sc = sl_bt_gatt_server_read_attribute_value(gattdb_button_counter, 0, sizeof(count), &length, &count);
        app_log_status_error(sc);
        count++;
        sc = sl_bt_gatt_server_write_attribute_value(gattdb_button_counter, 0, sizeof(count), &count);
        app_log_status_error(sc);
        app_log_info("  Button Pushed! ButtonCounter updated to: %d\r\n", count);
        sc = sl_bt_gatt_server_notify_all(gattdb_button_counter, sizeof(count), (uint8_t *)&count);
        app_log_status_error(sc);
      }

    /////////////////////////////////////////////////////////////////////////////
    // Put your additional application code here!                              //
    // This is called when button state changes.                               //
    // Do not call blocking functions from here!                               //
    /////////////////////////////////////////////////////////////////////////////
  }
}

/******************************************************************************
 * Bluetooth stack event handler.
 * This overrides the default weak implementation.
 *
 * @param[in] evt Event coming from the Bluetooth stack.
 *****************************************************************************/
void sl_bt_on_event(sl_bt_msg_t *evt)
{
  sl_status_t sc;

  switch (SL_BT_MSG_ID(evt->header)) {
    // -------------------------------
    // This event indicates the device has started and the radio is ready.
    // Do not call any stack command before receiving this boot event!
    case sl_bt_evt_system_boot_id:
      // Create an advertising set.
      sc = sl_bt_advertiser_create_set(&advertising_set_handle);
      app_assert_status(sc);

      // Generate data for advertising
      sc = sl_bt_legacy_advertiser_generate_data(advertising_set_handle,
                                                 sl_bt_advertiser_general_discoverable);
      app_assert_status(sc);

      // Set advertising interval to 100ms.
      sc = sl_bt_advertiser_set_timing(
        advertising_set_handle,
        160, // min. adv. interval (milliseconds * 1.6)
        160, // max. adv. interval (milliseconds * 1.6)
        0,   // adv. duration
        0);  // max. num. adv. events
      app_assert_status(sc);

      // Start advertising and enable connections.
      sc = sl_bt_legacy_advertiser_start(advertising_set_handle,
                                         sl_bt_legacy_advertiser_connectable);
      app_assert_status(sc);

      // Button events can be received from now on.
      sl_button_enable(SL_SIMPLE_BUTTON_INSTANCE(0));

      app_log_info("Knight Service example initialized." APP_LOG_NL);

      break;

    // -------------------------------
    // This event indicates that a new connection was opened.
    case sl_bt_evt_connection_opened_id:
      app_log_info("Connection opened." APP_LOG_NL);
      break;

    // -------------------------------
    // This event indicates that a connection was closed.
    case sl_bt_evt_connection_closed_id:
      app_log_info("Connection closed." APP_LOG_NL);

      // Generate data for advertising
      sc = sl_bt_legacy_advertiser_generate_data(advertising_set_handle,
                                                 sl_bt_advertiser_general_discoverable);
      app_assert_status(sc);

      // Restart advertising after client has disconnected.
      sc = sl_bt_legacy_advertiser_start(advertising_set_handle,
                                         sl_bt_legacy_advertiser_connectable);
      app_assert_status(sc);
      break;

    // -------------------------------
    // This event indicates that the value of an attribute in the local GATT
    // database was changed by a remote GATT client.
    case sl_bt_evt_gatt_server_attribute_value_id:{
      sl_bt_evt_gatt_server_attribute_value_t *pPkt = &evt->data.evt_gatt_server_attribute_value;
      if (pPkt->attribute == gattdb_button_counter)
        {
              uint16_t * val = (uint16_t *)pPkt->value.data;
              app_log_info(" ButtonCounter New value: %d\r\n", *val);
            }
      else if (pPkt->attribute == gattdb_my_data1) {
              if (pPkt->value.len == 4) {
                uint8_t new_data2[4];
                new_data2[0] = pPkt->value.data[0] + pPkt->value.data[3];
                new_data2[1] = pPkt->value.data[1] + pPkt->value.data[3];
                new_data2[2] = pPkt->value.data[2] + pPkt->value.data[3];
                new_data2[3] = pPkt->value.data[3];

                sc = sl_bt_gatt_server_write_attribute_value(gattdb_my_data2, 0, sizeof(new_data2), new_data2);
                app_log_status_error(sc);

                sc = sl_bt_gatt_server_notify_all(gattdb_my_data2, sizeof(new_data2), new_data2);
                app_log_status_error(sc);

                app_log_info("  MyData2 updated to: %d, %d, %d, %d\r\n",
                             new_data2[0], new_data2[1], new_data2[2], new_data2[3]);
              }
              else {
                app_log_info("  Error: MyData1 requires exactly 4 bytes! Received %d\r\n", pPkt->value.len);
              }
            }

      break;}

    // -------------------------------
    // This event occurs when the remote device enabled or disabled the
    // notification.
    case sl_bt_evt_gatt_server_characteristic_status_id:{
      sl_bt_evt_gatt_server_characteristic_status_t *pPkt = &evt->data.evt_gatt_server_characteristic_status;
      if (pPkt->characteristic == gattdb_button_counter)
        {
              if (pPkt->client_config_flags & sl_bt_gatt_notification) {
                app_log_info("  ButtonCounter notifs enabled\r\n");
              } else {
                app_log_info("  ButtonCounter notifs disabled\r\n");
              }
            }

            if (pPkt->characteristic == gattdb_my_data2) {
              if (pPkt->client_config_flags & sl_bt_gatt_notification) {
                app_log_info("  MyData2 notifications ENABLED\r\n");
              } else {
                app_log_info("  MyData2 notifications DISABLED\r\n");
              }
            }
      break;}

    ///////////////////////////////////////////////////////////////////////////
    // Add additional event handlers here as your application requires!      //
    ///////////////////////////////////////////////////////////////////////////

    // -------------------------------
    // Default event handler.
    default:
      break;
  }
}

/***************************************************************************//**
 * Simple Button
 * Button state changed callback
 * @param[in] handle Button event handle
 ******************************************************************************/
void sl_button_on_change(const sl_button_t *handle)
{
  if (SL_SIMPLE_BUTTON_INSTANCE(0) == handle) {
    app_set_button_state();
  }
}

/***************************************************************************//**
 * Updates the Report Button characteristic.
 *
 * Checks the current button state and then writes it into the local GATT table.
 ******************************************************************************/
static sl_status_t update_report_button_characteristic(void)
{
  sl_status_t sc;
  uint8_t data_send;

  switch (sl_button_get_state(SL_SIMPLE_BUTTON_INSTANCE(0))) {
    case SL_SIMPLE_BUTTON_PRESSED:
      data_send = (uint8_t)SL_SIMPLE_BUTTON_PRESSED;
      break;

    case SL_SIMPLE_BUTTON_RELEASED:
      data_send = (uint8_t)SL_SIMPLE_BUTTON_RELEASED;
      break;

    default:
      // Invalid button state
      return SL_STATUS_FAIL; // Invalid button state
  }

  // Write attribute in the local GATT database.
  sc = sl_bt_gatt_server_write_attribute_value(gattdb_report_button,
                                               0,
                                               sizeof(data_send),
                                               &data_send);
  if (sc == SL_STATUS_OK) {
    app_log_info("Attribute written: 0x%02x" APP_LOG_NL, (int)data_send);
  }

  return sc;
}

/***************************************************************************//**
 * Sends notification of the Report Button characteristic.
 *
 * Reads the current button state from the local GATT database and sends it as a
 * notification.
 ******************************************************************************/
static sl_status_t send_report_button_notification(void)
{
  sl_status_t sc;
  uint8_t data_send;
  size_t data_len;

  // Read report button characteristic stored in local GATT database.
  sc = sl_bt_gatt_server_read_attribute_value(gattdb_report_button,
                                              0,
                                              sizeof(data_send),
                                              &data_len,
                                              &data_send);
  if (sc != SL_STATUS_OK) {
    return sc;
  }

  // Send characteristic notification.
  sc = sl_bt_gatt_server_notify_all(gattdb_report_button,
                                    sizeof(data_send),
                                    &data_send);
  if (sc == SL_STATUS_OK) {
    app_log_info("Notification sent: 0x%02x" APP_LOG_NL, (int)data_send);
  }
  return sc;
}
