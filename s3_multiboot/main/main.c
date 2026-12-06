/*
 * ESP32-S3 multiboot launcher ("firmware changer").
 *
 * Runs on every boot (it is the factory app). Lets you:
 *   - install a firmware .bin from the SD card into slot A (ota_0) or B (ota_1)
 *   - boot either installed slot
 * A booted guest firmware that does not self-validate rolls back to this
 * launcher on the next reset (CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE), so every
 * power-cycle returns here to pick again.
 *
 * Guests must be ESP32-S3 *app* images (not merged bins) built for this
 * partition table / bootloader. See the notes delivered with this firmware.
 *
 * Pinout (same side as the Flipper thormini build):
 *   OLED SSD1306 I2C : SDA=GPIO8, SCL=GPIO9, 0x3C
 *   Buttons to GND   : UP=4, DOWN=5, OK=6, LEFT=7, RIGHT=15, BACK=47
 *   SD card (SPI3)   : CS=42, SCK=21, MOSI=1, MISO=2
 */
#include <dirent.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sdmmc_cmd.h"
#include "u8g2.h"

/* ---------------- pins ---------------- */
#define OLED_SDA 8
#define OLED_SCL 9
#define OLED_ADDR 0x3C
#define BTN_UP 4
#define BTN_DOWN 5
#define BTN_OK 6
#define BTN_LEFT 7
#define BTN_RIGHT 15
#define BTN_BACK 47
#define SD_CS 42
#define SD_SCK 21
#define SD_MOSI 1
#define SD_MISO 2
#define SD_HOST SPI3_HOST

#define W 128
#define H 64
#define OLED_COL_OFFSET 0

#define MOUNT "/sd"

/* ---------------- OLED ---------------- */
static i2c_master_dev_handle_t oled;
static u8g2_t u8;

static void oled_cmds(const uint8_t* c, size_t n) {
    uint8_t b[40];
    b[0] = 0;
    memcpy(b + 1, c, n);
    i2c_master_transmit(oled, b, n + 1, 100);
}
static bool oled_init(void) {
    i2c_master_bus_handle_t bus;
    i2c_master_bus_config_t bc = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = OLED_SDA,
        .scl_io_num = OLED_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    if(i2c_new_master_bus(&bc, &bus) != ESP_OK) return false;
    i2c_device_config_t dc = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = OLED_ADDR, .scl_speed_hz = 400000};
    if(i2c_master_bus_add_device(bus, &dc, &oled) != ESP_OK) return false;
    static const uint8_t init[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D,
                                   0x14, 0x20, 0x02, 0xA1, 0xC8, 0xDA, 0x12, 0x81, 0xCF,
                                   0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0xAF};
    oled_cmds(init, sizeof(init));
    return true;
}
static uint8_t memcb(u8x8_t* x, uint8_t m, uint8_t a, void* p) {
    (void)a;
    (void)p;
    static const u8x8_display_info_t di = {
        .tile_width = W / 8, .tile_height = H / 8, .pixel_width = W, .pixel_height = H};
    if(m == U8X8_MSG_DISPLAY_SETUP_MEMORY) u8x8_d_helper_display_setup_memory(x, &di);
    return 1;
}
static void gfx_init(void) {
    uint8_t th;
    u8g2_SetupDisplay(&u8, memcb, u8x8_cad_empty, u8x8_byte_empty, u8x8_dummy_cb);
    u8g2_SetupBuffer(&u8, u8g2_m_16_8_f(&th), th, u8g2_ll_hvline_vertical_top_lsb, U8G2_R0);
    u8g2_InitDisplay(&u8);
    u8g2_SetFontPosTop(&u8);
}
static void flush(void) {
    const uint8_t* fb = u8g2_GetBufferPtr(&u8);
    for(int pg = 0; pg < H / 8; pg++) {
        uint8_t sp[] = {(uint8_t)(0xB0 | pg), (uint8_t)(OLED_COL_OFFSET & 0x0F),
                        (uint8_t)(0x10 | (OLED_COL_OFFSET >> 4))};
        oled_cmds(sp, sizeof(sp));
        uint8_t b[1 + W];
        b[0] = 0x40;
        memcpy(b + 1, fb + pg * W, W);
        i2c_master_transmit(oled, b, sizeof(b), 100);
    }
}

/* ---------------- buttons ---------------- */
enum { EV_NONE, EV_UP, EV_DOWN, EV_OK, EV_BACK };

static int poll_button(void) {
    static int prev[5] = {1, 1, 1, 1, 1};
    const int pins[5] = {BTN_UP, BTN_DOWN, BTN_OK, BTN_BACK, BTN_LEFT};
    const int evs[5] = {EV_UP, EV_DOWN, EV_OK, EV_BACK, EV_BACK};
    int ev = EV_NONE;
    for(int i = 0; i < 5; i++) {
        int v = gpio_get_level(pins[i]);
        if(prev[i] == 1 && v == 0) ev = evs[i]; /* falling edge = press */
        prev[i] = v;
    }
    return ev;
}

/* ---------------- SD ---------------- */
static bool sd_ok;
static sdmmc_card_t* card;

static bool sd_mount(void) {
    spi_bus_config_t bus = {
        .mosi_io_num = SD_MOSI,
        .miso_io_num = SD_MISO,
        .sclk_io_num = SD_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000,
    };
    if(spi_bus_initialize(SD_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SD_HOST;
    host.max_freq_khz = 20000;
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.gpio_cs = SD_CS;
    slot.host_id = SD_HOST;
    esp_vfs_fat_sdmmc_mount_config_t mcfg = {
        .format_if_mount_failed = false, .max_files = 4, .allocation_unit_size = 16 * 1024};
    return esp_vfs_fat_sdspi_mount(MOUNT, &host, &slot, &mcfg, &card) == ESP_OK;
}

/* list *.bin on the SD root */
#define MAX_FILES 32
static char files[MAX_FILES][64];
static int n_files;

static void scan_bins(void) {
    n_files = 0;
    DIR* d = opendir(MOUNT);
    if(!d) return;
    struct dirent* e;
    while((e = readdir(d)) && n_files < MAX_FILES) {
        const char* dot = strrchr(e->d_name, '.');
        if(dot && (strcasecmp(dot, ".bin") == 0)) {
            strncpy(files[n_files], e->d_name, sizeof(files[0]) - 1);
            n_files++;
        }
    }
    closedir(d);
}

/* ---------------- slot names (nvs) ---------------- */
static char slot_name[2][40];

static void load_names(void) {
    nvs_handle_t h;
    if(nvs_open("mboot", NVS_READONLY, &h) != ESP_OK) {
        slot_name[0][0] = slot_name[1][0] = 0;
        return;
    }
    size_t l = sizeof(slot_name[0]);
    if(nvs_get_str(h, "a", slot_name[0], &l) != ESP_OK) slot_name[0][0] = 0;
    l = sizeof(slot_name[1]);
    if(nvs_get_str(h, "b", slot_name[1], &l) != ESP_OK) slot_name[1][0] = 0;
    nvs_close(h);
}
static void save_name(int slot, const char* name) {
    nvs_handle_t h;
    if(nvs_open("mboot", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_str(h, slot ? "b" : "a", name);
    nvs_commit(h);
    nvs_close(h);
    strncpy(slot_name[slot], name, sizeof(slot_name[0]) - 1);
}

static const esp_partition_t* slot_part(int slot) {
    return esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, slot ? ESP_PARTITION_SUBTYPE_APP_OTA_1 : ESP_PARTITION_SUBTYPE_APP_OTA_0,
        NULL);
}

/* ---------------- UI helpers ---------------- */
static void screen_msg(const char* l1, const char* l2) {
    u8g2_ClearBuffer(&u8);
    u8g2_SetFont(&u8, u8g2_font_7x13B_tr);
    u8g2_DrawStr(&u8, (W - u8g2_GetStrWidth(&u8, l1)) / 2, 18, l1);
    if(l2) {
        u8g2_SetFont(&u8, u8g2_font_5x7_tr);
        u8g2_DrawStr(&u8, (W - u8g2_GetStrWidth(&u8, l2)) / 2, 38, l2);
    }
    flush();
}

static void header(const char* t) {
    u8g2_SetDrawColor(&u8, 1);
    u8g2_DrawBox(&u8, 0, 0, W, 11);
    u8g2_SetDrawColor(&u8, 0);
    u8g2_SetFont(&u8, u8g2_font_5x7_tr);
    u8g2_DrawStr(&u8, 2, 2, t);
    u8g2_SetDrawColor(&u8, 1);
}

static void draw_list(const char* const* items, int n, int sel) {
    u8g2_SetFont(&u8, u8g2_font_6x12_tr);
    const int rows = 4;
    int top = sel - rows / 2;
    if(top < 0) top = 0;
    if(top > n - rows) top = n > rows ? n - rows : 0;
    for(int i = 0; i < rows && top + i < n; i++) {
        int idx = top + i, y = 14 + i * 13;
        if(idx == sel) {
            u8g2_DrawBox(&u8, 0, y - 1, W, 12);
            u8g2_SetDrawColor(&u8, 0);
        }
        char line[26];
        snprintf(line, sizeof(line), "%.24s", items[idx]);
        u8g2_DrawStr(&u8, 3, y, line);
        if(idx == sel) u8g2_SetDrawColor(&u8, 1);
    }
}

static int menu(const char* title, const char* const* items, int n) {
    int sel = 0;
    while(1) {
        u8g2_ClearBuffer(&u8);
        header(title);
        draw_list(items, n, sel);
        flush();
        int e;
        do {
            e = poll_button();
            vTaskDelay(pdMS_TO_TICKS(15));
        } while(e == EV_NONE);
        if(e == EV_UP) sel = (sel + n - 1) % n;
        else if(e == EV_DOWN) sel = (sel + 1) % n;
        else if(e == EV_OK) return sel;
        else if(e == EV_BACK) return -1;
        vTaskDelay(pdMS_TO_TICKS(120)); /* debounce between actions */
    }
}

/* ---------------- install from SD ---------------- */
static void install_to_slot(int slot) {
    if(!sd_ok) {
        screen_msg("No SD card", "insert & reboot");
        vTaskDelay(pdMS_TO_TICKS(1500));
        return;
    }
    scan_bins();
    if(n_files == 0) {
        screen_msg("No .bin on SD", NULL);
        vTaskDelay(pdMS_TO_TICKS(1500));
        return;
    }
    const char* items[MAX_FILES];
    for(int i = 0; i < n_files; i++) items[i] = files[i];
    char title[24];
    snprintf(title, sizeof(title), "PICK .BIN -> %c", slot ? 'B' : 'A');
    int pick = menu(title, items, n_files);
    if(pick < 0) return;

    char path[96];
    snprintf(path, sizeof(path), MOUNT "/%s", files[pick]);
    FILE* f = fopen(path, "rb");
    if(!f) {
        screen_msg("Open failed", files[pick]);
        vTaskDelay(pdMS_TO_TICKS(1500));
        return;
    }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    const esp_partition_t* part = slot_part(slot);
    if(!part || size <= 0 || (size_t)size > part->size) {
        screen_msg("Too big / no slot", NULL);
        fclose(f);
        vTaskDelay(pdMS_TO_TICKS(1800));
        return;
    }

    esp_ota_handle_t ota;
    if(esp_ota_begin(part, size, &ota) != ESP_OK) {
        screen_msg("OTA begin fail", NULL);
        fclose(f);
        vTaskDelay(pdMS_TO_TICKS(1800));
        return;
    }

    static uint8_t buf[4096];
    long done = 0;
    bool err = false;
    size_t r;
    while((r = fread(buf, 1, sizeof(buf), f)) > 0) {
        if(esp_ota_write(ota, buf, r) != ESP_OK) {
            err = true;
            break;
        }
        done += r;
        if((done & 0x3FFF) == 0 || done == size) {
            u8g2_ClearBuffer(&u8);
            header("INSTALLING");
            char l[24];
            snprintf(l, sizeof(l), "%ld / %ld KB", done / 1024, size / 1024);
            u8g2_SetFont(&u8, u8g2_font_6x12_tr);
            u8g2_DrawStr(&u8, 4, 24, l);
            int pct = (int)(done * 100 / size);
            u8g2_DrawFrame(&u8, 4, 42, 120, 10);
            u8g2_DrawBox(&u8, 6, 44, pct * 116 / 100, 6);
            flush();
        }
    }
    fclose(f);

    if(err || esp_ota_end(ota) != ESP_OK) {
        screen_msg("Install FAILED", "bad image?");
        vTaskDelay(pdMS_TO_TICKS(2000));
        return;
    }
    save_name(slot, files[pick]);
    screen_msg("Installed OK", files[pick]);
    vTaskDelay(pdMS_TO_TICKS(1500));
}

static void run_slot(int slot) {
    const esp_partition_t* part = slot_part(slot);
    if(!part) {
        screen_msg("No slot", NULL);
        vTaskDelay(pdMS_TO_TICKS(1200));
        return;
    }
    esp_err_t e = esp_ota_set_boot_partition(part);
    if(e != ESP_OK) {
        screen_msg("Slot empty/bad", "install first");
        vTaskDelay(pdMS_TO_TICKS(1800));
        return;
    }
    screen_msg(slot ? "Booting B..." : "Booting A...", slot_name[slot][0] ? slot_name[slot] : NULL);
    vTaskDelay(pdMS_TO_TICKS(700));
    esp_restart();
}

void app_main(void) {
    nvs_flash_init();
    /* Keep the launcher (factory) marked valid so rollback always lands here. */
    esp_ota_mark_app_valid_cancel_rollback();
    /* Normalize default boot to the launcher itself. */
    const esp_partition_t* fct =
        esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
    if(fct) esp_ota_set_boot_partition(fct);

    const gpio_config_t btn = {
        .pin_bit_mask = (1ULL << BTN_UP) | (1ULL << BTN_DOWN) | (1ULL << BTN_OK) |
                        (1ULL << BTN_LEFT) | (1ULL << BTN_RIGHT) | (1ULL << BTN_BACK),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&btn);

    if(!oled_init()) {
        /* no screen: nothing to drive the UI, just idle */
        while(1) vTaskDelay(pdMS_TO_TICKS(1000));
    }
    gfx_init();
    load_names();
    sd_ok = sd_mount();

    while(1) {
        char run_a[48], run_b[48];
        snprintf(run_a, sizeof(run_a), "Run A: %s", slot_name[0][0] ? slot_name[0] : "(empty)");
        snprintf(run_b, sizeof(run_b), "Run B: %s", slot_name[1][0] ? slot_name[1] : "(empty)");
        const char* items[] = {run_a, run_b, "Install -> A (SD)", "Install -> B (SD)",
                               sd_ok ? "SD: mounted" : "SD: not found"};
        int sel = menu("FIRMWARE CHANGER", items, 5);
        switch(sel) {
        case 0: run_slot(0); break;
        case 1: run_slot(1); break;
        case 2: install_to_slot(0); break;
        case 3: install_to_slot(1); break;
        case 4:
            sd_ok = sd_mount();
            break; /* retry mount */
        default: break;
        }
    }
}
