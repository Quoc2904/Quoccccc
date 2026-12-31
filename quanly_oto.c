/* Mô phỏng quản lý ô tô kết nối mạng - 4 nút: 3, 9, 17, 25
 * Biên dịch: gcc -std=c99 -Wall quanly_oto.c -o quanly_oto
 * Chuỗi in ra không dấu để tránh lỗi font trên console.
 */
#include <stdio.h>
#include <stdlib.h>

#define N 4            /* số nút mạng */
#define MAX_CAR 20
#define RING 32        /* vòng Chord m = 5 bit: 0..31 */
#define NONE (-1)

static const int NODE[N] = {3, 9, 17, 25};   /* tăng dần theo vòng Chord */

/* Thông tin ô tô. Chỉ số nút (0..3) được dùng thay cho định danh nút. */
typedef struct {
    int used, id, home;
    int cur;           /* vị trí thật của xe */
} Car;

static Car car[MAX_CAR];
/* Dữ liệu mà các nút lưu giữ */
static int local[N][MAX_CAR];   /* xe đang gắn tại nút (cũng là thư mục lá) */
static int fwd[N][MAX_CAR];     /* con trỏ chuyển tiếp */
static int homeTab[MAX_CAR];    /* lưu tại nút gốc của xe */
static int dhtTab[MAX_CAR];     /* lưu tại successor(hash(id)) */
static int domTab[2][MAX_CAR];  /* thư mục miền D1={3,9}, D2={17,25} */
static int rootTab[MAX_CAR];    /* thư mục gốc: xe thuộc miền nào */

/* ---------- Tiện ích ---------- */
static int read_int(const char *msg) {
    char buf[64];
    int x;
    for (;;) {
        printf("%s", msg);
        fflush(stdout);
        if (!fgets(buf, sizeof buf, stdin)) exit(0);
        if (sscanf(buf, "%d", &x) == 1) return x;
        printf("Vui long nhap so.\n");
    }
}

static int node_index(int nodeId) {
    for (int i = 0; i < N; i++)
        if (NODE[i] == nodeId) return i;
    return NONE;
}

static int find_car(int id) {
    for (int c = 0; c < MAX_CAR; c++)
        if (car[c].used && car[c].id == id) return c;
    return NONE;
}

static int read_node(const char *msg) {
    int n;
    while ((n = node_index(read_int(msg))) == NONE)
        printf("Nut phai la 3, 9, 17 hoac 25.\n");
    return n;
}

static void print_addr(int c) {
    printf("10.0.%d.%d", NODE[car[c].cur], c + 10);
}

static int hash_id(int id) { return id % RING; }

/* successor(key): nút đầu tiên có định danh >= key (quay vòng) */
static int successor(int key) {
    for (int i = 0; i < N; i++)
        if (NODE[i] >= key) return i;
    return 0;
}

/* ---------- Quản lý ô tô ---------- */
/* Gắn xe vào nút n và cập nhật mọi cấu trúc định vị */
static void attach(int c, int n) {
    car[c].cur = n;
    local[n][c] = 1;
    fwd[n][c] = NONE;          /* cắt vòng lặp nếu xe quay lại nút cũ */
    homeTab[c] = n;
    dhtTab[c] = n;
    domTab[n / 2][c] = n;
    rootTab[c] = n / 2;
}

static int add_car(int id, int n) {
    if (id <= 0 || find_car(id) != NONE) return 0;
    for (int c = 0; c < MAX_CAR; c++) {
        if (car[c].used) continue;
        car[c].used = 1;
        car[c].id = id;
        car[c].home = n;
        for (int i = 0; i < N; i++) { local[i][c] = 0; fwd[i][c] = NONE; }
        domTab[0][c] = domTab[1][c] = NONE;
        attach(c, n);
        return 1;
    }
    return 0;
}

static void move_car(int c, int n) {
    int old = car[c].cur;
    if (old == n) { printf("Xe dang o nut %d.\n", NODE[n]); return; }
    printf("\nXe %d di chuyen: nut %d -> nut %d\n  Dia chi cu : ", car[c].id, NODE[old], NODE[n]);
    print_addr(c);
    local[old][c] = 0;
    domTab[old / 2][c] = NONE;
    attach(c, n);
    fwd[old][c] = n;
    printf("\n  Dia chi moi: ");
    print_addr(c);
    printf("\n  Cap nhat: con tro %d->%d; nut goc %d; nut DHT %d; thu muc phan cap\n",
           NODE[old], NODE[n], NODE[car[c].home], NODE[successor(hash_id(car[c].id))]);
}

static void list_cars(void) {
    printf("\n%-6s %-8s %-9s %-9s %-9s %s\n", "Xe", "Nut goc", "Nut HT", "Khoa", "Nut DHT", "Dia chi");
    for (int c = 0; c < MAX_CAR; c++) {
        if (!car[c].used) continue;
        int k = hash_id(car[c].id);
        printf("%-6d %-8d %-9d %-9d %-9d ", car[c].id, NODE[car[c].home],
               NODE[car[c].cur], k, NODE[successor(k)]);
        print_addr(c);
        printf("\n");
    }
}

/* ---------- Tìm kiếm ----------
 * Mỗi hàm trả về số lượt liên hệ tới nút KHÁC nút đang giữ yêu cầu.
 * s: nút phát sinh truy vấn; v: in chi tiết hay không.
 */
static void hop(int *at, int to, int *count, const char *why, int v) {
    if (*at == to) {
        if (v) printf("  Nut %d: %s (tai cho, khong ton lien he)\n", NODE[to], why);
    } else {
        (*count)++;
        if (v) printf("  [%d] Nut %d -> nut %d: %s\n", *count, NODE[*at], NODE[to], why);
        *at = to;
    }
}

static void found(int c, int v) {
    if (v) {
        printf("  => Tim thay xe %d tai nut %d, dia chi ", car[c].id, NODE[car[c].cur]);
        print_addr(c);
        printf("\n");
    }
}

/* Multicast trong nhóm (mask bit i = nút i); không thấy thì hỏi các nút còn lại.
 * mask = 15 chính là Broadcast. */
static int search_cast(int c, int s, int mask, int v) {
    int count = 0, ok = 0;
    if (local[s][c]) { if (v) printf("  Xe co ngay tai nut %d\n", NODE[s]); found(c, v); return 0; }
    for (int round = 0; round < 2 && !ok; round++) {
        int group = round == 0 ? mask : (~mask & 15);
        if (round == 1 && v) printf("  Khong co trong nhom -> gui tiep cac nut con lai\n");
        for (int i = 0; i < N; i++) {
            if (i == s || !(group & (1 << i))) continue;
            count++;
            if (v) printf("  [%d] Nut %d -> nut %d: co xe? %s\n", count, NODE[s], NODE[i],
                          local[i][c] ? "CO" : "khong");
            if (local[i][c]) ok = 1;
        }
    }
    found(c, v);
    return count;
}

static int search_broadcast(int c, int s, int v) { return search_cast(c, s, 15, v); }

/* Bắt đầu từ nút gốc (địa chỉ đầu tiên của xe) rồi đi theo chuỗi con trỏ */
static int search_forward(int c, int s, int v) {
    int count = 0, at = s;
    if (!local[s][c]) {
        hop(&at, car[c].home, &count, "diem bat dau chuoi", v);
        while (!local[at][c])
            hop(&at, fwd[at][c], &count, "di theo con tro", v);
    }
    found(c, v);
    return count;
}

static int search_home(int c, int s, int v) {
    int count = 0, at = s;
    if (!local[s][c]) {
        hop(&at, car[c].home, &count, "hoi nut goc", v);
        hop(&at, homeTab[c], &count, "chuyen den vi tri da dang ky", v);
    }
    found(c, v);
    return count;
}

/* Chord chỉ dùng successor: đi từng nút theo vòng đến nút quản lý khóa */
static int search_chord(int c, int s, int v) {
    int count = 0, at = s;
    int key = hash_id(car[c].id), owner = successor(key);
    if (v) printf("  hash(%d) = %d mod %d = %d, nut quan ly = %d\n",
                  car[c].id, car[c].id, RING, key, NODE[owner]);
    if (!local[s][c]) {
        while (at != owner)
            hop(&at, (at + 1) % N, &count, "chuyen den successor", v);
        hop(&at, dhtTab[c], &count, "nut quan ly khoa tra ve vi tri", v);
    }
    found(c, v);
    return count;
}

/* Đi lên đến khi thư mục có bản ghi của xe, rồi đi xuống.
 * Thư mục miền và thư mục gốc được tính là các nút thư mục riêng. */
static int search_hier(int c, int s, int v) {
    int count = 0, d = s / 2;
    if (local[s][c]) { if (v) printf("  Thu muc la %d co ban ghi\n", NODE[s]); found(c, v); return 0; }
    count++;
    if (v) printf("  [%d] Nut %d -> thu muc mien D%d\n", count, NODE[s], d + 1);
    if (domTab[d][c] == NONE) {
        count++;
        if (v) printf("  [%d] D%d khong co -> len thu muc goc\n", count, d + 1);
        d = rootTab[c];
        count++;
        if (v) printf("  [%d] Goc -> xuong thu muc mien D%d\n", count, d + 1);
    }
    count++;
    if (v) printf("  [%d] D%d -> xuong nut la %d\n", count, d + 1, NODE[domTab[d][c]]);
    found(c, v);
    return count;
}

typedef int (*SearchFn)(int, int, int);
static const char *NAME[] = {"Broadcast", "Multicast", "Forwarding", "Home-based", "Chord", "Hierarchical"};

static int run_method(int m, int c, int s, int mask, int v) {
    static const SearchFn fn[] = {search_broadcast, NULL, search_forward,
                                  search_home, search_chord, search_hier};
    if (v) printf("\n--- %s (hoi tu nut %d) ---\n", NAME[m], NODE[s]);
    return m == 1 ? search_cast(c, s, mask, v) : fn[m](c, s, v);
}

static void compare(int c, int s, int mask) {
    int res[6];
    for (int m = 0; m < 6; m++) res[m] = run_method(m, c, s, mask, 1);

    printf("\n=== SO SANH (xe %d, hoi tu nut %d) ===\n", car[c].id, NODE[s]);
    for (int m = 0; m < 6; m++) printf("%-14s: %d luot lien he\n", NAME[m], res[m]);

    printf("\n=== So luot lien he theo tung nut truy van ===\n%-14s", "Phuong phap");
    for (int i = 0; i < N; i++) printf(" Tu %-3d", NODE[i]);
    printf(" TB\n");
    for (int m = 0; m < 6; m++) {
        int sum = 0;
        printf("%-14s", NAME[m]);
        for (int i = 0; i < N; i++) {
            int k = run_method(m, c, i, mask, 0);
            sum += k;
            printf(" %-6d", k);
        }
        printf(" %.2f\n", (double)sum / N);
    }
}

/* Nhập nhóm multicast, trả về mặt nạ bit */
static int read_group(void) {
    int k, mask = 0;
    do k = read_int("So nut trong nhom multicast (1-4): "); while (k < 1 || k > N);
    for (int i = 0; i < k; i++) mask |= 1 << read_node("  Nut: ");
    return mask;
}

/* Kịch bản: xe 101 đi 3 -> 9 -> 17 -> 25, truy vấn từ nút 17 */
static void demo(void) {
    int c = find_car(101);
    if (c == NONE) { add_car(101, 0); c = find_car(101); }
    printf("\n===== DEMO: xe 101, nut goc %d =====\n", NODE[car[c].home]);
    for (int n = 0; n < N; n++)
        if (n != car[c].cur) move_car(c, n);
    compare(c, 2, (1 << 2) | (1 << 3));   /* nhóm {17, 25} */
}

int main(void) {
    add_car(101, 0);   /* nút 3  */
    add_car(205, 1);   /* nút 9  */
    add_car(310, 2);   /* nút 17 */
    add_car(412, 3);   /* nút 25 */

    for (;;) {
        printf("\n===== QUAN LY O TO =====\n"
               "1. Danh sach   2. Them xe   3. Xoa xe   4. Di chuyen xe\n"
               "5. Tim xe theo 1 phuong phap   6. So sanh tat ca   7. Demo   0. Thoat\n");
        int ch = read_int("Chon: ");
        if (ch == 0) break;
        if (ch == 1) list_cars();
        else if (ch == 2) {
            int id = read_int("Dinh danh xe (so duong): ");
            int n = read_node("Nut ban dau: ");
            printf(add_car(id, n) ? "Da them.\n" : "Ma khong hop le, bi trung hoac danh sach day.\n");
        } else if (ch >= 3 && ch <= 6) {
            int c = find_car(read_int("Dinh danh xe: "));
            if (c == NONE) { printf("Khong tim thay xe.\n"); continue; }
            if (ch == 3) {
                car[c].used = 0;
                printf("Da xoa.\n");
            } else if (ch == 4) {
                move_car(c, read_node("Nut den: "));
            } else {
                int s = read_node("Truy van tu nut: ");
                if (ch == 6) { compare(c, s, read_group()); continue; }
                int m;
                do m = read_int("1.Broadcast 2.Multicast 3.Forwarding 4.Home 5.Chord 6.Phan cap: ");
                while (m < 1 || m > 6);
                int mask = m == 2 ? read_group() : 15;
                int k = run_method(m - 1, c, s, mask, 1);
                printf("So luot lien he: %d\n", k);
            }
        } else if (ch == 7) demo();
        else printf("Lua chon khong hop le.\n");
    }
    return 0;
}
