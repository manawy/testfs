#include "write.h"
#include "zephyr/devicetree.h"
#include "zephyr/logging/log_core.h"

#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/storage/disk_access.h>
#include <zephyr/logging/log.h>
#include <zephyr/fs/fs.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/spi.h>

//#include <zephyr/drivers/rtc.h>

LOG_MODULE_REGISTER(write_thread, LOG_LEVEL_DBG);

#if defined(CONFIG_FAT_FILESYSTEM_ELM)

#include <ff.h>

/*
 *  Note the fatfs library is able to mount only strings inside _VOLUME_STRS
 *  in ffconf.h
 */
#if defined(CONFIG_DISK_DRIVER_MMC)
#define DISK_DRIVE_NAME "SD2"
#else
#define DISK_DRIVE_NAME "SD"
#endif

#define DISK_MOUNT_PT "/"DISK_DRIVE_NAME":"

static FATFS fat_fs;
/* mounting info */
static struct fs_mount_t mp = {
    .type = FS_FATFS,
    .fs_data = &fat_fs,
};

#elif defined(CONFIG_FILE_SYSTEM_EXT2)

#include <zephyr/fs/ext2.h>

#define DISK_DRIVE_NAME "SD"
#define DISK_MOUNT_PT "/ext"

static struct fs_mount_t mp = {
    .type = FS_EXT2,
    .flags = FS_MOUNT_FLAG_NO_FORMAT,
    .storage_dev = (void *)DISK_DRIVE_NAME,
    .mnt_point = "/ext",
};

#endif

#if defined(CONFIG_FAT_FILESYSTEM_ELM)
#define FS_RET_OK FR_OK
#else
#define FS_RET_OK 0
#endif


#define MAX_PATH 128
#define SOME_FILE_NAME "some.dat"
#define SOME_DIR_NAME "some"
#define SOME_REQUIRED_LEN MAX(sizeof(SOME_FILE_NAME), sizeof(SOME_DIR_NAME))

const struct spi_dt_spec spi1 = SPI_DT_SPEC_GET(DT_NODELABEL(sdhc0), SPI_OP_MODE_SLAVE);

//const struct device *const rtc = DEVICE_DT_GET(DT_ALIAS(rtc));

/*
static int get_date_time(struct rtc_time* tm) {
    int ret = rtc_get_time(rtc, tm);
    if (ret < 0) {
        LOG_ERR("Cannot read date time: %d\n", ret);
        return ret;
    }
    return 0;
}
*/

static int lsdir(const char *path);
static bool write_to_file(const char *base_path)
{
    char path[MAX_PATH];
    struct fs_file_t file;
    int base = strlen(base_path);

    fs_file_t_init(&file);

    /*
    struct rtc_time tm;

    if (get_date_time(&tm) < 0) {
        return false;
    }
    */

    strncpy(path, base_path, sizeof(path));

    path[base++] = '/';
    path[base] = 0;
    strcat(&path[base], SOME_FILE_NAME);

    if (fs_open(&file, path, FS_O_CREATE | FS_O_RDWR | FS_O_APPEND) != 0) {
        LOG_ERR("Failed to open file %s", path);
        return false;
    }
    LOG_PRINTK("writing to file \n");
    char buf[128];
    strcpy(buf, "Hello !");
    /*sprintf(buf, "%04d-%02d-%02d %02d:%02d:%02d\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);*/
    int ret = fs_write(&file, buf, strlen(buf));
    if (ret < 0) {
        LOG_ERR("FAIL: write %s: %d", path, ret);
    }

    if (fs_close(&file)) {
        LOG_ERR("Failed to open file %s", path);
        return false;
    }
    return true;
}


static const char *disk_mount_pt = DISK_MOUNT_PT;
void write_thread(void *p1, void *p2, void *p3) {

    LOG_PRINTK("hello \n");
    if (!spi_is_ready_dt(&spi1)) {
        LOG_ERR("SPI1 is not ready");
        LOG_PRINTK("%d\n", spi_cs_is_gpio_dt(&spi1));

        while (!spi_is_ready_dt(&spi1)) {
            k_sleep(K_SECONDS(1));
        }
    } else {
        LOG_ERR("SPI1 is not ready");
        LOG_PRINTK("Spi1 ready\n");
    }

    k_sleep(K_SECONDS(1));
    /*
    // Check if the RTC is ready
    if (!device_is_ready(rtc)) {
        LOG_ERR("I2C RTC device is not ready\n");
    }
    */
    /* raw disk i/o */
    do {
        static const char *disk_pdrv = DISK_DRIVE_NAME;
        uint64_t memory_size_mb;
        uint32_t block_count;
        uint32_t block_size;

        if (disk_access_ioctl(disk_pdrv,
            DISK_IOCTL_CTRL_INIT, NULL) != 0) {
            LOG_ERR("Storage init ERROR!");

            break;
        }

        if (disk_access_ioctl(disk_pdrv,
                DISK_IOCTL_GET_SECTOR_COUNT, &block_count)) {
            LOG_ERR("Unable to get sector count");
            break;
        }
        LOG_INF("Block count %u", block_count);

        if (disk_access_ioctl(disk_pdrv,
                DISK_IOCTL_GET_SECTOR_SIZE, &block_size)) {
            LOG_ERR("Unable to get sector size");
            break;
        }
        LOG_PRINTK("Sector size %u\n", block_size);

        memory_size_mb = (uint64_t)block_count * block_size;
        LOG_PRINTK("Memory Size(MB) %u\n", (uint32_t)(memory_size_mb >> 20));

        if (disk_access_ioctl(disk_pdrv,
                    DISK_IOCTL_CTRL_DEINIT, NULL) != 0) {
            LOG_ERR("Storage deinit ERROR!");
            break;
        }
    } while (0);

    k_sleep(K_SECONDS(1));
    mp.mnt_point = disk_mount_pt;

    int res = fs_mount(&mp);
    if (res != FS_RET_OK) {
        LOG_PRINTK("Error mounting disk.\n");
        k_sleep(K_SECONDS(1));
    }
    while (1) {
        /* Try to unmount and remount the disk */
        bool has_written = write_to_file(disk_mount_pt);
        if (has_written) {
            LOG_PRINTK("Success !\n");
        } else {
            LOG_ERR("failed !");
        }
        k_sleep(K_SECONDS(5));
    }

    fs_unmount(&mp);
}

