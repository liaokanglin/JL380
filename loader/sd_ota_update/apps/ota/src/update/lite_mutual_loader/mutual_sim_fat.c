#ifdef SUPPORT_MS_EXTENSIONS_APP
#pragma bss_seg(".mutual_sim_fat.data.bss")
#pragma data_seg(".mutual_sim_fat.data")
#pragma const_seg(".mutual_sim_fat.text.const")
#pragma code_seg(".mutual_sim_fat.text")
#endif

#include "lite_mutual_loader/mutual_sim_fat.h"
#include "lite_mutual_loader/mutual_jlfs.h"
/* #include "sd_driver.h" */
/* #include "uart.h" */
#include "device.h"
#include "sd_card.h"

#define FATFS_EXFAT 1
#define FATFS_MUTIL_FS_CHECK 1



static void ASCII_ToUpper(void *buf, u32 len)
{
    while (len--) {
        if ((((u8 *)buf)[len] >= 'a') && (((u8 *)buf)[len] <= 'z')) {
            ((u8 *)buf)[len] -= 'a' - 'A';
        }
    }
}

static FATFS fat_fs = {0};

static const u8 one_table[] = {0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4};

static u8 get_one_count(u8 tt)
{
    return one_table[tt & 0x0f] + one_table[(tt >> 4)];
}

static u8 get_powerof2(u32 n)
{
    u8 i = 0;
    while ((n >>= 1) != 0) {
        i++;
    }
    return i;
}

static u8 fat_read_device(FATFS *fs, u8 *buf, u32 addr, u32 sec_num)
{
    u8 err = 0;
    err = dev_bulk_read(fs->hdev, buf, addr, sec_num);
    if (err > 0) {
        err = FR_OK;
    } else {
        err = FR_DISK_ERROR;
    }
    return err;
}

static FRESULT  move_window(FATFS *fs, SWIN_BUF *wbuf, u32 sector)
{
    FRESULT res = FR_OK;
    if (NULL == wbuf) {
        wbuf = &fs->wbuf;
    }
    if (wbuf->sector != sector) {
        if (res == FR_OK) {
            res = fat_read_device(fs, wbuf->win, sector, 1);
            if (res != FR_OK) {
                sector = 0xFFFFFFFF;
                res =  FR_DISK_ERROR;
                fs->wbuf.sector = sector;
            }
            wbuf->sector = sector;
        }
    }
    return res;
}

static u32 clust2sect(FATFS *fs, u32 clust)
{
    clust -= 2;
    if (clust >= (fs->n_fatent - 2)) {
        return 0;
    }
    return (((u32)clust << fs->csize) + fs->database) << fs->sector_512size;
}

static u16 ld_word_func(u8 *p)
{
    return (u16)p[1] << 8 | p[0];
}

static u32 ld_dword_func(u8 *p)
{
    return (u32)p[3] << 24 | p[2] << 16 | p[1] << 8 | p[0];
}

static FRESULT check_fat(FATFS *fs, u32 bootsect)
{
    u8 fmt;
    u8 n_fats;
    u32 fatsize, totalsect, maxclust;
    /* u32 sects_fat; */
    u32 block_size = ld_word_func(&fs->wbuf.win[BPB_BytsPerSec_l]);
    fs->sector_512size = get_powerof2(block_size / 512);
    fs->s_size = fs->sector_512size + 9;
    fs_printf("fat12 or 16 or 32\n");
    u8 byte_per_sector_l = fs->wbuf.win[BPB_BytsPerSec_l];
    if (byte_per_sector_l != 0) {
        return FR_NO_FILESYSTEM;
    }
    u8 byte_per_sector_h = get_powerof2(fs->wbuf.win[BPB_BytsPerSec_h]);
    //必须为512/1024/2048/4096, BIT 9,10,11,12
    fs_printf("ck fat 01\n");
    if ((byte_per_sector_h == 0) || (byte_per_sector_h > 4)) {
        return FR_NO_FILESYSTEM;
    }
    fs_printf("ck fat 02\n");
    fs_printf("ck fat 03\n");
#if FATFS_MUTIL_FS_CHECK
    fatsize = ld_word_func(&(fs->wbuf.win[BPB_FATSz16]));
    if (!fatsize) {
        fatsize = ld_dword_func(&(fs->wbuf.win[BPB_FATSz32]));
    }
#else
    fatsize = ld_dword_func(&(fs->wbuf.win[BPB_FATSz32]));
#endif
    /* sects_fat = fatsize; */
    n_fats = fs->wbuf.win[BPB_NumFATs];				/* Number of FAT copies */
    if (n_fats == 0) {
        return FR_NO_FILESYSTEM;
    }
    fs_printf("ck fat 04\n");
    fatsize *= n_fats;							/* (Number of sectors in FAT area) */
    if (ld_word_func(&fs->wbuf.win[BPB_RsvdSecCnt]) == 0) {
        return FR_NO_FILESYSTEM;
    }
    fs_printf("fs->wbuf.win -2\n");
    fs->fatbase = bootsect + ld_word_func(&fs->wbuf.win[BPB_RsvdSecCnt]);	/* FAT start sector (lba) */
    u8 sector_per_clust = get_one_count(fs->wbuf.win[BPB_SecPerClus]);
    fs_printf("ck fat 05\n");
    if (sector_per_clust != 1) {
        return FR_NO_FILESYSTEM;    //必须为2的整数倍
    }
    fs_printf("ck fat 06\n");
    fs->csize = get_powerof2(fs->wbuf.win[BPB_SecPerClus]);	/* Number of sectors per cluster */
    if ((fs->sector_512size + fs->csize + 9) > 16) {
        return FR_NO_FILESYSTEM;    //簇大小最大不能超过64Kbytes(可以是64Kbytes)
    }
    fs_printf("ck fat 07\n");
    fs->n_rootdir = ld_word_func(&fs->wbuf.win[BPB_RootEntCnt]);	/*Nmuber of root directory entries */
    totalsect = ld_word_func(&fs->wbuf.win[BPB_TotSec16]);		/*Number of sectors on the file system */
    if (!totalsect) {
        totalsect = ld_dword_func(&fs->wbuf.win[BPB_TotSec32]);
    }
    maxclust = (totalsect				/* n_fatent = Last cluster# + 1 */
                - ld_word_func(&fs->wbuf.win[BPB_RsvdSecCnt]) - fatsize - fs->n_rootdir / (16 << fs->sector_512size)/*(fs->s_size/32)*/
               ) >> fs->csize;
    fmt = FS_FAT12;										/* Determine the FAT sub type */
    if (maxclust >= MIN_FAT16) {
        fmt = FS_FAT16;
    }
    if (maxclust >= MIN_FAT32) {
        fmt = FS_FAT32;
    }
#if (0 == FATFS_MUTIL_FS_CHECK)
    else {
        return -1;
    }
#endif
    fs->n_fatent = maxclust + 2;
    if (fmt == FS_FAT32) {
        fs->dirbase = ld_dword_func(&fs->wbuf.win[BPB_RootClus]);    /* Root directory start cluster */
    }
#if FATFS_MUTIL_FS_CHECK
    else {
        fs->dirbase = (fs->fatbase + fatsize);    /* Root directory start sector (lba) */
    }
#endif
    fs->database = (fs->fatbase + fatsize + fs->n_rootdir / (16 << fs->sector_512size /*fs->s_size/32*/));	/* Data start sector (lba) */
    fs->fs_type = fmt;
    return FR_OK;
}

static FRESULT check_exfat(FATFS *fs, u32 bootsect)
{
    u8 n_fats;
    u32 sects_fat;

    fs_printf("check exfat\n");
    n_fats       = fs->wbuf.win[BPB_NumberOfFats];
    if (n_fats == 0) {
        printf("\n >>>[test]:func = %s,line= %d\n", __FUNCTION__, __LINE__);
        return FR_NO_FILESYSTEM;
    }

    sects_fat    = ld_dword_func(&fs->wbuf.win[BPB_FatLength]);
    fs->csize        = fs->wbuf.win[BPB_SectorsPerClusterShift];
    fs->fatbase      = bootsect + ld_dword_func(&fs->wbuf.win[BPB_FatOffset]) + ((fs->wbuf.win[BPB_VolumeFlags] & 1) ? sects_fat : 0);
    fs->n_rootdir    = 0;
    fs->database     = bootsect + ld_dword_func(&fs->wbuf.win[BPB_ClusterHeapOffset]);
    fs->n_fatent    = ld_dword_func(&fs->wbuf.win[BPB_ClusterCount]);
    fs->dirbase      = ld_dword_func(&fs->wbuf.win[BPB_FirstClusterOfRootDirectory]);
    fs->fs_type      = FS_EXFAT;

    return FR_OK;
}

static FRESULT check_fs(FATFS *fs, u32 bootsect)
{
    FRESULT res;
    fs_printf("check 00fs\n");
    fs_printf(">>>[test]:bootsect = %d\n", bootsect);
    fs_printf(" :check_fs\n");
    if (move_window(fs, 0, bootsect)) {
        return FR_NO_FILESYSTEM;
    }
#if FATFS_EXFAT
    if ((ld_dword_func(&fs->wbuf.win[3]) == 0x41465845) && (fs->wbuf.win[7] == 'T')) {
        //EXFAT
        res = check_exfat(fs, bootsect);
        if (FR_OK != res) {
            return res;
        }
        fs_printf("exfat\n");
    } else
#endif
    {
        res = check_fat(fs, bootsect);
        fs_printf(" : check fat res\n");
        if (FR_OK != res) {
            return res;
        }
        fs_printf("fat12 or fat16 or fat32\n");
    }
    fs_printf("fs->fs_type = 0x%x\n", fs->fs_type);

    fs_printf(">>>[test]:fs = 0x%p\n", fs);
    fs_printf("fs->database = %d\n", fs->database);
    fs_printf("fs->dirbase = %d\n", fs->dirbase);
    fs_printf("fs->fatbase = %d\n", fs->fatbase);
    fs_printf("fs->n_rootdir = %d\n", fs->n_rootdir);
    fs->boot_sect = bootsect;
    return FR_OK;
}

#if FATFS_MUTIL_FS_CHECK
/*----------------------------------------------------------------------------*/
/** @brief: 分区表DPT检查
    @param:
    @return: true:有分区 false 无有效分区
    @note:
*/
/*----------------------------------------------------------------------------*/
static bool check_dpt(u8 *dpt_buf)
{
    bool mbr;
    u32 start_sec, nsec;
    u8 dpt_cnt;

    for (dpt_cnt = 0; dpt_cnt < 4; dpt_cnt++, dpt_buf += 16) {
        mbr = true;
        start_sec = ld_dword_func(&dpt_buf[8]);
        nsec = ld_dword_func(&dpt_buf[12]);

        if ((dpt_buf[0] != 0) && (dpt_buf[0] != 0x80)) {
            mbr = false;
        }

        if (dpt_buf[4] == 0) {
            mbr = false;
        }

        if (start_sec == 0 || start_sec == 0xffffffff) {
            mbr = false;
        }

        if (nsec == 0) {
            mbr = false;
        }
        if (mbr == true) {
            return mbr;
        }
    }
    return false;
}

/*----------------------------------------------------------------------------*/
/** @brief: fat文件系统检查
    @param:
    @return:0:dbr, 1:可能是mbr 2:无效
			dbr：需要再寻找mbr位置
			mbr：直接使用该分区
    @note:
*/
/*----------------------------------------------------------------------------*/
static u32 check_fs_api(u8 *databuf)
{
    int fs_format = 1; //0:dbr, 1:可能是mbr 2:无效
    if (ld_word_func(&databuf[510]) != 0xAA55) {	/* 0x55aa,Check record signature (always placed at offset 510 even if the sector size is >512) */
        fs_format = 2;
    }
    if ((ld_dword_func(&databuf[54]) & 0xFFFFFF) == 0x544146) {	/* Check "FAT" string */
        /* if (false == check_dpt(&databuf[446])) { */
        fs_format = 0;
        /* } */
    }
    if ((ld_dword_func(&databuf[82]) & 0xFFFFFF) == 0x544146) {	/* Check "FAT" string */
        if (memcmp(&databuf[0x1AE], "Apple", 5)) {				/* ZEOR-NONE : this is NOT apple device */
            if (false == check_dpt(&databuf[446])) {
                fs_format = 0;
            }
        }
    }
    if ((ld_dword_func(&databuf[3]) == 0x41465845) && (databuf[7] == 'T')) {	//EXFAT
        if (false == check_dpt(&databuf[446])) {
            fs_format = 0;
        }
    }

    if (0 == memcmp(&databuf[3], "NTFS", 4)) {	//NTFS 不支持
        fs_format = 2;
    }

    if (fs_format == 1) {
        if (false == check_dpt(&databuf[446])) {
            if (ld_dword_func(&databuf[3]) == 0x4f44534d) {
                fs_printf("is dbr ");
                fs_format = 0;
            } else if (ld_dword_func(&databuf[3]) == 0x4957534d) {
                fs_printf("is mswin ");
                fs_format = 0;
            } else if (ld_dword_func(&databuf[3]) == 0x5346544E) {
                fs_printf("is ntfs ");
                fs_format = 2;
            }
        }
    }
    return fs_format;
}

static FRESULT f_mount(FATFS  *fs, u32 bootsect, char drive_sel)
{
    u8  *tbl;
    u8 mbr_cnt;
    FRESULT res;
    fs_printf("f_mount %d\n", bootsect);
    fs->wbuf.sector = 0xffffffff;

    for (mbr_cnt = 0; mbr_cnt < 4; mbr_cnt++) {
        fs_printf("check mbr\n");

        if (move_window(fs, 0, bootsect << fs->sector_512size)) {
            fs_printf("fr disk err\n");
            return FR_DISK_ERROR;
        }
        res = check_fs_api(&(fs->wbuf.win[0]));
        /* printf(">>>[test]:res = %d\n", res); */
        /* put_buf(&fs->wbuf.win[0], 512); */
        if (0 == res) {
            goto __check_fs;
        } else if (2 == res) {
            fs_printf("FR_NO_FILESYSTEM\n");
            return FR_NO_FILESYSTEM;					/* No FAT volume is found */
        }

        tbl = &fs->wbuf.win[MBR_Table + mbr_cnt * 16];

        if (tbl[4]) {	//可能为MBR,0x1C2:分区标志类型,不能为0
            if ((tbl[4] == 0x05) || (tbl[4] == 0x0f)) {	//可能为扩展分区
                res = f_mount(fs, bootsect + ld_dword_func(&tbl[8]), drive_sel);
                if (res == FR_OK) {
                    return FR_OK;
                }
            } else if (check_fs(fs, bootsect + ld_dword_func(&tbl[8])) == FR_OK) {
                fs_printf("XXXXX----\n");
                return FR_OK;
            }
        }
    }
__check_fs:
    if (check_fs(fs, bootsect) == FR_OK) {
        fs_printf("FR_OK BUUUUUUUUUUUUUUUUUUUUUUUU\n");
        return FR_OK;
    }

    fs_printf("222-FR_NO_FILESYSTEM\n");
    return FR_NO_FILESYSTEM;					/* No FAT volume is found */
}
#endif


int fat_init(const u8 *dev_name)
{
    FATFS *fs = &fat_fs;
    if ((dev_name == NULL) || (0 == dev_name[0])) {
        return -1;
    }
    fs->hdev = dev_open(dev_name, NULL);
    if (fs->hdev == NULL) {
        printf(">>>[test]:dev_open %s error\n", (const char *)dev_name);
        return -1;
    }
    /* fs->DEV_No = DEV_No; */
    int res = -1;

    //原处理再MBR时，此裁减单独处理
    fs->sector_512size = 0;
    fs->s_size = fs->sector_512size + 9;

#if FATFS_MUTIL_FS_CHECK
    if (FR_OK == f_mount(fs, 0, 1)) {
        res = 0;
    }
#else
    int sector = 0;
    if (fat_read_device(fs, fs->wbuf.win, 0, 1) != FR_OK) {
        return -1;
    }
    char fatfs_flag = 0;
    if (fs->wbuf.win[1] == 0x58) {
        fatfs_flag = 1;
    }
#if FATFS_EXFAT
    if (fs->wbuf.win[1] == 0x78 || fs->wbuf.win[1] == 0x76) {
        fatfs_flag = 1;
    }
#endif
    if ((fs->wbuf.win[0] == 0xeb) && (fatfs_flag) && (fs->wbuf.win[2] == 0x90)) {
        sector = 0;
    } else {
        sector = ld_dword_func(&fs->wbuf.win[446 + 8]);
    }
    fs->wbuf.sector = 0xffffffff;
    if (FR_OK == check_fs(fs, sector)) {
        res = 0;
    }
#endif
    return res;
}

static void load_dirinfo(DIR *dj, DIRINFO  *dir_info)
{
    if (0 == (u32)dir_info) {
        memset(dj, 0, sizeof(DIR));
        return;
    }
    memcpy(&dj->obj, &dir_info->obj, sizeof(FFOBJID));

}

static void f_opendir(FATFS *fs, DIR *dj)
{
    u32 clust = dj->obj.sclust;
    if (clust == ROOT_DIR) {	//open root dir
        if (fs->fs_type >= FS_FAT32) {
            clust = fs->dirbase;    //根目录所在起始簇
        }
    }
    dj->clust = clust;						/* Current cluster */
    dj->csect = clust ? clust2sect(fs, clust) : (fs->dirbase << fs->sector_512size);//Current sector
    dj->cindex = -1;
}


static u32 get_fat(FATFS *fs, u32 clust)
{
    u16 wc, bc, fatsect;
    u32 result;
    if (clust >= 2 && clust < fs->n_fatent) {
        result = fs->fatbase << fs->sector_512size;
        switch (fs->fs_type) {
#if FATFS_MUTIL_FS_CHECK
        case FS_FAT12 :

            bc = (u16)clust * 3 / 2;
            if (move_window(fs, 0, result + bc / 512U)) {
                break;
            }
            wc = fs->wbuf.win[bc % 512U];
            bc++;
            if (move_window(fs, 0, result + bc / 512U)) {
                break;
            }
            wc |= (u16)fs->wbuf.win[bc % 512U] << 8;
            result = (clust & 1) ? (wc >> 4) : (wc & 0xFFF);
            return result;

        case FS_FAT16 :

            fatsect = ((u8)clust) * 2;
            if (move_window(fs, 0, result + clust / 256)) {
                break;
            }
            result = ld_word_func(&fs->wbuf.win[fatsect]);
            return result;
#endif

        case FS_FAT32 :
        case FS_EXFAT :
            fatsect = ((u8)clust & 0x7f) * 4;
            if (move_window(fs, 0, result + clust / 128)) {
                break;
            }
            result = ld_dword_func(&fs->wbuf.win[fatsect]);
            if (fs->fs_type == FS_FAT32) {
                result &= 0x0FFFFFFF;
            }
            return result;
        }
    }
    return 1;
}

static u32 get_fat_by_obj(FATFS *fs, FFOBJID *obj, W_DIRINFO *winfo, u32 clst)
{
    u32 cs = 0;
#if FATFS_EXFAT
    if (FS_EXFAT == fs->fs_type) {
        /* fs_printf(" : exfat get fat tab %d, %d, %d\n", obj->fsize, obj->sclust, obj->attrib); */
        if (((0 != obj->fsize)  && (0 != obj->sclust)) || (!(obj->attrib & AM_FCH))) {
            u32 cofs = clst - obj->sclust;
            u32 clen = ((obj->fsize - 1)  >> fs->s_size) >> fs->csize;
            // fs_deg_u32(clen); fs_deg_u32( fs->s_size  ); fs_deg_u32(fs->csize); fs_printf(" : clen\n");
            if ((obj->attrib & AM_FCH) && (cofs <= clen)) {
                cs = (cofs == clen) ? 0xffffffff : (clst + 1);
            } else if ((obj->attrib & AM_FRG) && (cofs < winfo->n_cont)) { //第一块连续簇块内
                cs = clst + 1;
            } else if ((obj->attrib & (AM_FCH | AM_FRG)) != AM_FCH) {
                /* y_printf(">>>[test]:n_frag = %d\n", winfo->n_frag); */
                if (winfo->n_frag != 0) { //簇链增长中
                    cs = 0xffffffff;
                } else {
                    cs = get_fat(fs, clst);
                }
            } else { //新添加除去警告
                cs = (u32) - 1;
            }

        } else {
            return 1;
        }
    } else
#endif
    {
        cs = get_fat(fs, clst);            /* Check the cluster status */
    }
    return cs;

}

static void create_name(
    u8 *sfn,			/* Pointer to the directory object */
    const char **path	/* Pointer to pointer to the segment in the path string */
)
{
    u8 c, ni, i;
    u8 *p = (u8 *)*path;
    /* Create file name in directory form */
    memset((u8 *)sfn, ' ', 11);
    i = 0;
    ni = 8;
    for (;; p++) {
        c = *p;
        if (c <= ' ' || c == '/') {
            break;    /* Break on end of segment */
        } else if (c == '.' || i >= ni) {
            if (ni != 8 || c != '.') {
                break;
            }
            i = 8;
            ni = 11;
            continue;
        }
        if (IsDBCS1(c) && i < ni - 1) { /* DBC 1st byte? Get 2nd byte */
            sfn[i++] = c;
            sfn[i++] = *++p;
        } else {                        /* Single byte code */
            if (IsLower(c)) {
                c -= 0x20;    /* toupper */
            }
            sfn[i++] = c;
        }
    }
    *path = (const char *)p;
    /* sfn = 0; */
}

static u8 file_name_cmp(char *src, char *dst, u8 len)
{
    u8 counter = 1;             //用于处理文件名中'*'
    u8 star = 0;				//有没有'*'

    while (len--) {
        if (star) {
            if (counter == 8) {	//后缀名部分不再使用通配符'*'
                star = 0;
            }
        } else if (*src != *dst) {                       //比较不相等
            if (*dst == '?') {
                return 1;
            } else if (*dst == '*') {
                star = 1;
            } else {
                return 0;
            }
        } else if (*dst == '\0') {									//同时结束
            return 1;
        }
        counter++;
        src++;
        dst++;
    }
    return 1;
}


static u8 dir_next(FATFS *fs, DIR *dj, u8 stretch)
{
    u16 cindex = dj->cindex;
    cindex++;

    if (cindex == 0xffff) {
        return 0;   /* Report EOT when index has reached 65535 */
    }
    if ((cindex != 0) && ((cindex & 0x0f) == 0)) {
        dj->csect++; /* Next sector */
        if (dj->clust == 0) {
            if (cindex >= fs->n_rootdir) {
                fs_printf("err 01\n");
                return 0;    /* Reached to end of table */
            }
        } else {
            if ((cindex & (UL1_SHIFT_R((4 + fs->sector_512size + fs->csize)))) == 0) {
                u32 clust;
                /* clust = get_fat(fs, dj->clust); */
                clust = get_fat_by_obj(fs, &dj->obj, &dj->wdir, dj->clust);
                if (clust < 2) {
                    fs_printf("err 02\n");
                    return 0;
                }
                if (clust >= fs->n_fatent) {	/* When it reached end of dynamic table */
                    return 0;
                }
                dj->clust = clust;
                dj->csect = clust2sect(fs, clust);
            }
        }
    }
    dj->cindex = cindex;
    return 1;
}

static void get_dinfo(u8 *dir, DIRINFO *dinfo)
{
    memcpy(dinfo->fname, dir, 11);
    if (dinfo->fname[0] == 0x05) {
        dinfo->fname[0] = (char)0xE5;
    }
    dinfo->obj.attrib = dir[DIR_Attr] & (~AM_FCH);
    dinfo->obj.fsize = ld_dword_func((u8 *)(&dir[DIR_FileSize]));
    dinfo->obj.sclust = ((u32)ld_word_func(&dir[DIR_FstClusHI]) << 16) | ld_word_func(&dir[DIR_FstClusLO]);
}

static FRESULT f_readnextdir(FATFS *fs, DIR *dj, DIRINFO *dinfo, FS_NAME *fs_n)
{
    u8 *dir;
    u8 c;
    u8 sfn[15];
    u8 cnt = 0;
    u8 len = 0;
    memset(dinfo->fname, ' ', 11);
    dinfo->fname[11] = '\0';
    dinfo->fs = fs;
    while (1) {
        if (0 == dir_next(fs, dj, 0)) {
            return FR_DIR_END;
        }
        if (move_window(fs, 0, dj->csect)) {
            return FR_RW_ERROR;
        }
        dir = &fs->wbuf.win[(dj->cindex & 0x0f) * SZ_DIR];
        /* printf(">>>[test]:addr = 0x%x\n", dj->csect); */
        /* put_buf(dir, 32); */
        u8 NTres = dir[DIR_NTres];
        c = dir[DIR_Name];
        if (c == 0) {
            return FR_DIR_END;
        }

#if FATFS_EXFAT
        if (fs->fs_type == FS_EXFAT) {
            switch (c) {
            case 0x85:
                memcpy((u8 *)&dinfo->dj, (u8 *)dj, sizeof(DIR));
                memset(&dinfo->wdir, 0, sizeof(W_DIRINFO));
                dinfo->obj.attrib = dir[DIR_AttrexFAT] & 0x37;
                break;
            case 0xC0:
                dinfo->obj.fsize  = ld_dword_func(&dir[DIR_FileSizeexFAT]);
                dinfo->obj.sclust = ld_dword_func(&dir[DIR_FstClustexFAT]);
                dinfo->obj.attrib |= (dir[DIR_FileChainFlags] & 2) ? AM_FCH : 0;
                memset((u8 *)sfn, ' ', 15);
                cnt = dir[DIR_NameLen];
                //cnt = (cnt > 10) ? 10 : cnt;
                len = 0;
                break;
            case 0xC1:
                dir += 2;			//名称开始在第二个位置
                if (cnt <= 15) {				//最后一个目录项
                    if (len != 0) {	//sfn中已经有数据
                        len -= cnt;
                        memcpy((u8 *)sfn, (u8 *)(sfn + cnt), len);
                    }
                    for (c = 0; c < cnt; c++) {
                        if (*(dir + c * 2) == '\0') {
                            sfn[len++] = ' ';
                        } else {
                            sfn[len++] = *(dir + c * 2);
                        }
                    }
                    /* toLower(sfn, len); */
                    ASCII_ToUpper(sfn, len);
                    if ((dinfo->obj.attrib & AM_DIR)) {			//是目录
                        /* continue; */
                        return FR_FIND_DIR;
                    } else {								//是文件
                        for (c = len; c != 0xff; c--) {			//从后面找出.的位置
                            if (sfn[c] == '.') {
                                break;
                            }
                        }

                        if (c > 8) {
                            memcpy(dinfo->fname, (u8 *)(sfn + c - 8), 8);
                        } else {
                            memcpy(dinfo->fname, (u8 *)sfn, c);
                        }

                        c++;
                        len -= c;
                        if (len > 3) {
                            len = 3;
                        }
                        memcpy(dinfo->fname + 8, (u8 *)(sfn + c), len);
                        return FR_FIND_FILE;
                    }
                } else {
                    cnt -= 15;
                    len = 15;
                    for (c = 0; c < 15; c++) {
                        if (*(dir + c * 2) == '\0') {
                            sfn[c] = ' ';
                        } else {
                            sfn[c] = *(dir + c * 2);
                        }
                    }
                }
                break;
            }
        } else
#endif
        {
            if ((c == '.') || (c == 0xE5)) {
                continue;
            }
            if (!(dir[DIR_Attr] & AM_VOL)) {
                get_dinfo(dir, dinfo);
                if ((dir[DIR_Attr] & AM_DIR)) {
                    return FR_FIND_DIR;
                } else {
                    return FR_FIND_FILE;
                }
            }
        }
    }
}

static FRESULT dir_find(
    FATFS *fs,
    DIR *dj,			/* Pointer to the directory object linked to the file name */
    DIRINFO *dinfo,
    u8 *fname,     /* target dir name want to find*/
    FS_NAME *lfn
)
{
    FRESULT res;
    do {
        memset(dinfo->fname, 0, 12);
        res = f_readnextdir(fs, dj, dinfo, lfn);
        if (res >= FR_DIR_END) {
            break;
        }
        if (file_name_cmp(dinfo->fname, (char *)fname, 11)) {
            break;    /* Is it a valid entry? */
        }
    } while (res < FR_DIR_END);
    return res;
}

static FRESULT follow_path(  /* FR_OK(0): successful, !=0: error code */
    FATFS *fs,
    DIR *dj,			/* Directory object to return last directory and found object */
    char *sfn,
    DIRINFO *dinfo,
    const char *path,	/* Full-path string to find a file or directory */
    FS_NAME *lfn
)
{
    FRESULT res;
    u8 *fname = (u8 *)sfn;

    if (*path == '/') {			/* '/' path means the root directory */
        load_dirinfo(dj, (void *)0);
        f_opendir(fs, dj);
    }
    for (;;) {
        if (*path == '/') {
            path++;
        }
        create_name(fname, &path);	/* Get a segment */
        res = dir_find(fs, dj, dinfo, fname, lfn);		/* Find it */
        if (res >= FR_DIR_END) {				/* Could not find the object */
            if (*path == '\0') {
                fs_printf("follow_path return no file\n");
                return FR_NO_FILE;
            } else {
                fs_printf("follow_path return no path\n");
                return FR_NO_PATH;
            }
        }

#if FATFS_EXFAT
        //dinfo->cd2_index = dj->cd2_index;
        //dinfo->cd2_sect = dj->cd2_sect;
        dinfo->wdir.n_frag = 0;
#endif
        load_dirinfo(dj, dinfo);
        if (*path == '\0') {
            return FR_OK;    /* Last segment match. Function completed. */
        }
        f_opendir(fs, dj);
    }
}

static FRESULT f_sim_open(FIL *fp, char *path, u8 mode)
{
    FRESULT res;
    char sfn[12];
    DIR dj;
    /* u8 *dir; */
    FATFS *fs = &fat_fs;
    memset((u8 *)sfn, 0, sizeof(sfn));
    memset((u8 *)fp, 0, sizeof(FIL));
    memset((u8 *)(&fp->fs_msg.dinfo), 0, sizeof(DIRINFO));
    fp->fs = fs;
    fp->fs_msg.dinfo.fs = fs;
    res = follow_path(fs, &dj, sfn, &fp->fs_msg.dinfo, path, &fp->fs_n);
    /* dir = (u8 *)&fs->wbuf.win[(dj.cindex & 0x0f) * SZ_DIR]; */
    if (res == FR_OK) {
        fs_printf("F_OPEN B\n");
        memcpy((u8 *)&fp->fs_msg.dj, (u8 *)&dj, sizeof(DIR));
        memcpy((u8 *)&fp->fs_msg.dinfo.dj, (u8 *)&dj, sizeof(DIR));
        fp->flag = mode;                    /* File access mode */
        fp->start_clust = fp->fs_msg.dinfo.obj.sclust;      /* File start cluster */
        fp->fptr = 0;                       /* File pointer */
        fp->csect = 0;
        fp->end_clust = fp->start_clust;
    }
    return res;
}

static u32 get_cluster(FIL *fp, u32 clust)
{
    u32 result, cls;
    u8 first_newcls = 1;
    FATFS *fs = fp->fs;
    if ((clust >= fp->start_clust) && (clust < fp->end_clust)) {
        return ++clust;
    }
    /* result = get_fat(fs, clust); */
    result = get_fat_by_obj(fs, &fp->fs_msg.dinfo.obj, &fp->fs_msg.dinfo.wdir, clust);
    for (;;) {
        /* cls = get_fat(fs, clust); */
        cls = get_fat_by_obj(fs, &fp->fs_msg.dinfo.obj, &fp->fs_msg.dinfo.wdir, clust);
        if (cls == (fp->end_clust + 1)) {
            fp->end_clust = cls;
        } else if (first_newcls) {			//上一个连续簇已经结束，新的开始
            if (cls >= 2) {
                fp->start_clust = fp->end_clust = cls;
            }
        } else {
            break;
        }
        if (((u8)clust & 0x7f) == 0x7f) {
            break;
        }
        clust = cls;
        first_newcls = 0;
    }
    return result;
}

static int f_sim_read(FIL *fp, u8 *buff, u16 btr)
{
    u16 rcnt;
    u16 offset;
    u16 rlen;
    DIRINFO *dinfo = &fp->fs_msg.dinfo;
    FATFS *fs = fp->fs;
    if (fp->flag & FA__ERROR) {			/* Aborted file? */
        goto f_read_err;
    }
    if (fp->flag & FDISK__ERROR) {			/* Aborted file? */
        goto f_read_err1;
    }
    u32 fremain = (dinfo->obj.fsize - fp->fptr);
    if (btr > fremain) {
        rlen = fremain;
        memset(buff + rlen, 0, btr - rlen);
        btr = fremain;		/* Truncate btr by remaining bytes */
    }
    rlen = btr;
    for (; btr; fp->fptr += rcnt, buff += rcnt, btr -= rcnt) {
        if ((fp->fptr & (UL1_SHIFT_R((fs->s_size + fs->csize)))) == 0) {
            u32 clust = 0;
            clust = (fp->fptr == 0) ? dinfo->obj.sclust : get_cluster(fp, fp->clust);
            if (clust < 2 || clust >= fs->n_fatent) {
                fp->flag |= FA__ERROR;;
                goto f_read_err;
            }
            fp->clust = clust;
            fp->csect = clust2sect(fs, fp->clust);
        }
        offset = fp->fptr & 0x1ff;
        rcnt = 512 - offset;
        if (rcnt > btr) {
            rcnt = btr;    /* Get partial sector data from sector buffer */
        }
        if (rcnt == 512) {
            if (FR_OK != fat_read_device(fs, buff, fp->csect, 1)) {
                fp->flag |= FDISK__ERROR;
                fp->fs->wbuf.sector = 0xFFFFFFFF;
                goto f_read_err1;
            }
            fp->csect++;
        } else {
            if (move_window(fs, 0, fp->csect) != FR_OK) {
                fp->flag |= FDISK__ERROR;
                goto f_read_err1;
            }
            memcpy(buff, fs->wbuf.win + offset, rcnt);
            if ((offset + rcnt) == 512) {
                fp->csect++;
            }
        }
    }
    return rlen;
f_read_err:
    memset(buff, 0, btr);                                            //clear buffer
    return -1; //FA__ERROR
f_read_err1:
    memset(buff, 0, btr);                                            //clear buffer
    return -2; //FDISK__ERROR
}

static FRESULT f_sim_seek(FIL *fp, u32 offsize)
{
    u32 clust, cnt;
    DIRINFO *dinfo = &fp->fs_msg.dinfo;
    FATFS *fs = fp->fs;
    if (offsize > dinfo->obj.fsize) {
        return FR_RW_ERROR;
    }
    if (offsize >= fp->fptr) {
        offsize -= fp->fptr;
    } else {
        fp->fptr = 0;
    }
    for (; offsize;) {
        cnt = fp->fptr & UL1_SHIFT_R(fs->s_size + fs->csize);
        if (cnt == 0) {
            clust = (fp->fptr == 0) ? dinfo->obj.sclust : get_cluster(fp, fp->clust);
            if (clust < 2 || clust >= fs->n_fatent) {
                fp ->flag |= FA__ERROR;
                return FR_FILE_ERR;
            }
            fp->clust = clust;
            fp->csect = clust2sect(fs, fp->clust);
            cnt = UL1_SHIFT(fs->s_size + fs->csize);
        } else {
            cnt = UL1_SHIFT(fs->s_size + fs->csize) - cnt;
        }
        if (cnt >= offsize) {
            cnt = offsize;
        }
        fp->csect += cnt / 512;
        if ((((u16)cnt & 0x1ff) + ((u16)fp->fptr & 0x1ff)) >= 512) {
            fp->csect++;
        }
        fp->fptr += cnt;
        offsize -= cnt;
    }
    return FR_OK;
}


u32 mutual_f_open(void *fp, char *path, u8 mode)
{
    return f_sim_open((FIL *)fp, path, mode);
}

u32 mutual_f_seek(void *fp, u32 offsize)
{
    return f_sim_seek((FIL *)fp, offsize);
}

u32 mutual_f_read(void *fp, void *buff, u32 btr)
{
    return f_sim_read((FIL *)fp, buff, btr);
}
