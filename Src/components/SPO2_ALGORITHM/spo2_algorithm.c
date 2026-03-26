#include "spo2_algorithm.h"

#define FreqS       25
#define BUFFER_SIZE (FreqS * 4)     // 100 samples = 4 seconds
#define MA4_SIZE    4               // 4-point moving average


#define SPO2_FILTER_SIZE 5
static int32_t spo2_buffer[SPO2_FILTER_SIZE] = {0};
static uint8_t spo2_idx = 0;
static int32_t spo2_filtered = 98;
static bool spo2_init = false;

const uint8_t uch_spo2_table[184] = {
    95, 95, 95, 96, 96, 96, 97, 97, 97, 97, 97, 98, 98, 98, 98, 98, 99, 99, 99, 99,
    99, 99, 99, 99, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
    100, 100, 100, 100, 99, 99, 99, 99, 99, 99, 99, 99, 98, 98, 98, 98, 98, 98, 97, 97,
    97, 97, 96, 96, 96, 96, 95, 95, 95, 94, 94, 94, 93, 93, 93, 92, 92, 92, 91, 91,
    90, 90, 89, 89, 89, 88, 88, 87, 87, 86, 86, 85, 85, 84, 84, 83, 82, 82, 81, 81,
    80, 80, 79, 78, 78, 77, 76, 76, 75, 74, 74, 73, 72, 72, 71, 70, 69, 69, 68, 67,
    66, 66, 65, 64, 63, 62, 62, 61, 60, 59, 58, 57, 56, 56, 55, 54, 53, 52, 51, 50,
    49, 48, 47, 46, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 31, 30, 29,
    28, 27, 26, 25, 23, 22, 21, 20, 19, 17, 16, 15, 14, 12, 11, 10, 9, 7, 6, 5,
    3, 2, 1
};

static int32_t an_x[BUFFER_SIZE];
static int32_t an_y[BUFFER_SIZE];

#define MIN(a, b) ((a) < (b) ? (a) : (b))

static void sort_ascend(int32_t *arr, int32_t n) {
    for (int32_t i = 1; i < n; i++) {
        int32_t temp = arr[i];
        int32_t j = i;
        while (j > 0 && temp < arr[j - 1]) {
            arr[j] = arr[j - 1];
            j--;
        }
        arr[j] = temp;
    }
}

static void peaks_above_min_height(int32_t *locs, int32_t *npks, int32_t *x, int32_t size, int32_t min_h) {
    int32_t i = 1, width;
    *npks = 0;

    while (i < size - 1) {
        if (x[i] > min_h && x[i] > x[i - 1]) {
            width = 1;
            while (i + width < size && x[i] == x[i + width]) width++;
            if (x[i] > x[i + width] && (*npks) < 15) {
                locs[(*npks)++] = i;
                i += width + 1;
            } else {
                i += width;
            }
        } else {
            i++;
        }
    }
}

static void remove_close_peaks(int32_t *locs, int32_t *npks, int32_t *x, int32_t min_dist) {
    if (*npks <= 1) return;

    int32_t indx[15];
    for (int32_t i = 0; i < *npks; i++) indx[i] = locs[i];

    for (int32_t i = 1; i < *npks; i++) {
        int32_t temp = indx[i];
        int32_t j = i;
        while (j > 0 && x[temp] > x[indx[j - 1]]) {
            indx[j] = indx[j - 1];
            j--;
        }
        indx[j] = temp;
    }

    int32_t new_npks = 0;
    locs[new_npks++] = indx[0];

    for (int32_t i = 1; i < *npks; i++) {
        int32_t dist = indx[i] - locs[new_npks - 1];
        if (dist > min_dist || dist < -min_dist) {
            locs[new_npks++] = indx[i];
        }
    }
    *npks = new_npks;
    sort_ascend(locs, *npks);
}

static void find_peaks(int32_t *locs, int32_t *npks, int32_t *x, int32_t size,
                       int32_t min_h, int32_t min_dist, int32_t max_num) {
    peaks_above_min_height(locs, npks, x, size, min_h);
    remove_close_peaks(locs, npks, x, min_dist);
    if (*npks > max_num) *npks = max_num;
}


static int32_t filter_spo2(int32_t raw_spo2)
{
    if (raw_spo2 < 0 || raw_spo2 > 100) {
        return spo2_filtered;
    }

    spo2_buffer[spo2_idx] = raw_spo2;
    spo2_idx = (spo2_idx + 1) % SPO2_FILTER_SIZE;

    int32_t sum = 0;
    for (int i = 0; i < SPO2_FILTER_SIZE; i++) {
        sum += spo2_buffer[i];
    }
    int32_t avg = sum / SPO2_FILTER_SIZE;

    if (!spo2_init || abs(avg - spo2_filtered) >= 2) {
        spo2_filtered = avg;
        spo2_init = true;
    }

    return spo2_filtered;
}

void maxim_heart_rate_and_oxygen_saturation(
    uint32_t *pun_ir_buffer, int32_t n_ir_buffer_length,
    uint32_t *pun_red_buffer,
    int32_t *pn_spo2, int8_t *pch_spo2_valid,
    int32_t *pn_heart_rate, int8_t *pch_hr_valid)
{
    uint32_t ir_mean = 0;
    int32_t i, k;
    int32_t th1 = 0, npks = 0;
    int32_t valley_locs[15] = {0};
    int32_t peak_sum = 0;
    int32_t y_ac, x_ac, y_dc_max, x_dc_max, y_dc_max_idx, x_dc_max_idx;
    int32_t ratio[5] = {0}, ratio_avg = 0, ratio_count = 0;
    int32_t nume, denom;
    int32_t raw_spo2 = -999;

    //Remove DC from IR
    for (k = 0; k < n_ir_buffer_length; k++) ir_mean += pun_ir_buffer[k];
    ir_mean /= n_ir_buffer_length;
    for (k = 0; k < n_ir_buffer_length; k++) {
        an_x[k] = -(int32_t)(pun_ir_buffer[k] - ir_mean);
    }

    //4-point moving average
    for (k = 0; k < BUFFER_SIZE - MA4_SIZE; k++) {
        an_x[k] = (an_x[k] + an_x[k+1] + an_x[k+2] + an_x[k+3]) / 4;
    }

    //Threshold estimation
    for (k = 0; k < BUFFER_SIZE; k++) th1 += an_x[k];
    th1 /= BUFFER_SIZE;
    if (th1 < 30) th1 = 30;
    if (th1 > 60) th1 = 60;

    //Find valleys (for heart rate)
    find_peaks(valley_locs, &npks, an_x, BUFFER_SIZE, th1, 4, 15);

    //Heart Rate
    if (npks >= 2) {
        for (k = 1; k < npks; k++) {
            peak_sum += valley_locs[k] - valley_locs[k-1];
        }
        peak_sum /= (npks - 1);
        *pn_heart_rate = (FreqS * 60) / peak_sum;
        *pch_hr_valid = 1;
    } else {
        *pn_heart_rate = -999;
        *pch_hr_valid = 0;
    }

    //Reload raw data
    for (k = 0; k < n_ir_buffer_length; k++) {
        an_x[k] = pun_ir_buffer[k];
        an_y[k] = pun_red_buffer[k];
    }

    //SpO2: AC/DC ratio
    ratio_count = 0;
    for (k = 0; k < npks - 1; k++) {
        int32_t start = valley_locs[k];
        int32_t end = valley_locs[k+1];
        if (end - start <= 3) continue;

        y_dc_max = x_dc_max = -16777216;
        y_dc_max_idx = x_dc_max_idx = start;

        for (i = start; i < end; i++) {
            if (an_x[i] > x_dc_max) { x_dc_max = an_x[i]; x_dc_max_idx = i; }
            if (an_y[i] > y_dc_max) { y_dc_max = an_y[i]; y_dc_max_idx = i; }
        }

        y_ac = an_y[start] + (an_y[end] - an_y[start]) * (y_dc_max_idx - start) / (end - start);
        y_ac = an_y[y_dc_max_idx] - y_ac;

        x_ac = an_x[start] + (an_x[end] - an_x[start]) * (x_dc_max_idx - start) / (end - start);
        x_ac = an_x[x_dc_max_idx] - x_ac;

        nume = (y_ac * x_dc_max) >> 7;
        denom = (x_ac * y_dc_max) >> 7;

        if (denom > 0 && ratio_count < 5 && nume != 0) {
            ratio[ratio_count++] = (nume * 100) / denom;
        }
    }

    //Median ratio
    if (ratio_count > 0) {
        sort_ascend(ratio, ratio_count);
        int32_t mid = ratio_count / 2;
        ratio_avg = (ratio_count > 1) ? (ratio[mid-1] + ratio[mid]) / 2 : ratio[mid];
    }

    //SpO2 lookup + FILTER
    if (ratio_avg > 2 && ratio_avg < 184) {
        raw_spo2 = uch_spo2_table[ratio_avg];
        *pch_spo2_valid = 1;
    } else {
        raw_spo2 = -999;
        *pch_spo2_valid = 0;
    }

    if (*pch_spo2_valid) {
        *pn_spo2 = filter_spo2(raw_spo2);
    } else {
        *pn_spo2 = -999;
    }
}