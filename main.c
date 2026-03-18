#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_LINE 1024
#define MAX_USERS 2000
#define MAX_FIELD 128
#define MAX_NODES 2000
#define MAX_PATH_LEN 2000

const char *ADMIN_FILE = "admins.txt";
const char *USER_FILE  = "users.txt";
const char *CONFIG_FILE = "maze_config.txt";

const char *default_img[4] = {
    "/mnt/data/WhatsApp Image 2025-11-24 at 9.08.02 PM.jpeg",
    "/mnt/data/WhatsApp Image 2025-11-24 at 9.13.09 PM.jpeg",
    "",
    ""
};
const char *default_edges[4] = {
    "maze1.edges",
    "maze2.edges",
    "maze3.edges",
    "maze4.edges"
};

typedef struct { char name[MAX_FIELD]; char pass[MAX_FIELD]; } Account;

int load_accounts(const char *filename, Account *out, int max) {
    FILE *f = fopen(filename, "r");
    if (!f) return 0;
    char buf[MAX_LINE];
    int n = 0;
    while (n < max && fgets(buf, sizeof(buf), f)) {
        char *p = strchr(buf, '\n'); if (p) *p = '\0';
        p = strchr(buf, ':');
        if (!p) continue;
        *p = '\0';
        strncpy(out[n].name, buf, MAX_FIELD-1); out[n].name[MAX_FIELD-1] = '\0';
        strncpy(out[n].pass, p+1, MAX_FIELD-1); out[n].pass[MAX_FIELD-1] = '\0';
        n++;
    }
    fclose(f);
    return n;
}

int append_account(const char *filename, const char *user, const char *pass) {
    FILE *f = fopen(filename, "a");
    if (!f) {
        f = fopen(filename, "w");
        if (!f) return 0;
    }
    fprintf(f, "%s:%s\n", user, pass);
    fclose(f);
    return 1;
}

int username_exists(const char *filename, const char *user) {
    Account buf[MAX_USERS];
    int n = load_accounts(filename, buf, MAX_USERS);
    for (int i = 0; i < n; ++i) if (strcmp(buf[i].name, user) == 0) return 1;
    return 0;
}

typedef struct {
    char image[MAX_FIELD];
    char edges[MAX_FIELD];
} MazeConfig;

MazeConfig mazes[4];

void write_default_config_if_missing() {
    FILE *f = fopen(CONFIG_FILE, "r");
    if (f) { fclose(f); return; }
    f = fopen(CONFIG_FILE, "w");
    if (!f) {
        perror("fopen");
        return;
    }
    for (int i = 0; i < 4; ++i) {
        fprintf(f, "maze%d.image=%s\n", i+1, default_img[i] ? default_img[i] : "");
        fprintf(f, "maze%d.edges=%s\n", i+1, default_edges[i] ? default_edges[i] : "");
    }
    fclose(f);
}

void load_config() {
    for (int i = 0; i < 4; ++i) {
        mazes[i].image[0] = '\0';
        mazes[i].edges[0] = '\0';
    }
    FILE *f = fopen(CONFIG_FILE, "r");
    if (!f) {
        write_default_config_if_missing();
        f = fopen(CONFIG_FILE, "r");
        if (!f) return;
    }
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), f)) {
        char *p = strchr(line, '\n'); if (p) *p = '\0';
        if (line[0] == '#' || strlen(line) < 3) continue;
        char key[MAX_FIELD], val[MAX_FIELD];
        if (sscanf(line, "%127[^=]=%127[^\n]", key, val) == 2) {
            for (int i = 0; i < 4; ++i) {
                char kimg[32], kedg[32];
                snprintf(kimg, sizeof(kimg), "maze%d.image", i+1);
                snprintf(kedg, sizeof(kedg), "maze%d.edges", i+1);
                if (strcmp(key, kimg) == 0) {
                    strncpy(mazes[i].image, val, MAX_FIELD-1); mazes[i].image[MAX_FIELD-1] = '\0';
                }
                if (strcmp(key, kedg) == 0) {
                    strncpy(mazes[i].edges, val, MAX_FIELD-1); mazes[i].edges[MAX_FIELD-1] = '\0';
                }
            }
        }
    }
    fclose(f);
}

void save_config() {
    FILE *f = fopen(CONFIG_FILE, "w");
    if (!f) { perror("fopen"); return; }
    for (int i = 0; i < 4; ++i) {
        fprintf(f, "maze%d.image=%s\n", i+1, mazes[i].image);
        fprintf(f, "maze%d.edges=%s\n", i+1, mazes[i].edges);
    }
    fclose(f);
}

typedef struct { int *nbr; int cap; int cnt; } AdjList;
static AdjList adj[MAX_NODES + 1];

void adj_init_node(int node) {
    if (node < 0 || node > MAX_NODES) return;
    if (adj[node].nbr == NULL) {
        adj[node].cap = 4;
        adj[node].nbr = malloc(sizeof(int) * adj[node].cap);
        if (!adj[node].nbr) { perror("malloc"); exit(1); }
        adj[node].cnt = 0;
    }
}

void adj_add_no_dup(int node, int val) {
    if (node < 0 || node > MAX_NODES || val < 0 || val > MAX_NODES) return;
    adj_init_node(node);
    for (int i = 0; i < adj[node].cnt; ++i) if (adj[node].nbr[i] == val) return;
    if (adj[node].cnt >= adj[node].cap) {
        adj[node].cap *= 2;
        int *tmp = realloc(adj[node].nbr, sizeof(int) * adj[node].cap);
        if (!tmp) { perror("realloc"); exit(1); }
        adj[node].nbr = tmp;
    }
    adj[node].nbr[adj[node].cnt++] = val;
}

int cmp_int(const void *a, const void *b) {
    return (*(int*)a - *(int*)b);
}

void sort_all_adj(int maxnode) {
    for (int i = 0; i <= maxnode; ++i) {
        if (adj[i].nbr && adj[i].cnt > 1) {
            qsort(adj[i].nbr, adj[i].cnt, sizeof(int), cmp_int);
        }
    }
}

int load_edges(const char *filename, int *out_maxnode, int *out_start, int *out_goal, int *out_edgecount) {
    *out_maxnode = 0;
    *out_start = -1;
    *out_goal = -1;
    *out_edgecount = 0;
    FILE *f = fopen(filename, "r");
    if (!f) return 0;
    char line[MAX_LINE];
    for (int i = 0; i <= MAX_NODES; ++i) {
        if (adj[i].nbr) { free(adj[i].nbr); adj[i].nbr = NULL; adj[i].cap = adj[i].cnt = 0; }
    }
    int edges_count = 0;
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p && isspace((unsigned char)*p)) p++;
        if (*p == '\0' || *p == '#') {
            if (strncmp(p, "# start", 7) == 0) {
                int s; if (sscanf(p+7, "%d", &s) == 1) *out_start = s;
            } else if (strncmp(p, "# goal", 6) == 0) {
                int g; if (sscanf(p+6, "%d", &g) == 1) *out_goal = g;
            }
            continue;
        }
        int u, v;
        if (sscanf(p, "%d %d", &u, &v) == 2) {
            if (u <= 0 || v <= 0) continue;
            if (u > MAX_NODES || v > MAX_NODES) {
                fprintf(stderr, "Warning: node id > MAX_NODES (%d)\n", MAX_NODES);
                continue;
            }
            adj_add_no_dup(u, v);
            adj_add_no_dup(v, u);
            if (u > *out_maxnode) *out_maxnode = u;
            if (v > *out_maxnode) *out_maxnode = v;
            edges_count++;
        }
    }
    fclose(f);
    sort_all_adj(*out_maxnode);
    *out_edgecount = edges_count;
    return 1;
}

static int visited[MAX_NODES + 1];
static int parent[MAX_NODES + 1];
static int visit_order[MAX_NODES + 1];
static int visit_count;

int dfs_recursive(int cur, int goal) {
    visited[cur] = 1;
    visit_order[visit_count++] = cur;
    if (cur == goal) return 1;
    AdjList *L = &adj[cur];
    for (int i = 0; L->nbr && i < L->cnt; ++i) {
        int nb = L->nbr[i];
        if (!visited[nb]) {
            parent[nb] = cur;
            if (dfs_recursive(nb, goal)) return 1;
        }
    }
    return 0;
}

void press_enter_to_continue() {
    printf("\nPress ENTER to continue...");
    fflush(stdout);
    getchar();  // waits for ENTER
}

int reconstruct_path(int start, int goal, int *out, int maxout) {
    int tmp[MAX_PATH_LEN];
    int t = 0;
    int cur = goal;
    while (cur != start && cur != 0 && t < MAX_PATH_LEN) {
        tmp[t++] = cur;
        cur = parent[cur];
    }
    if (cur == start) {
        tmp[t++] = start;
        int k = 0;
        for (int i = t-1; i >= 0 && k < maxout; --i) out[k++] = tmp[i];
        return k;
    }
    return 0;
}

void trim(char *s) {
    char *p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    int len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len-1])) s[--len] = '\0';
}

int parse_sequence(const char *s, int *out, int maxout) {
    int cnt = 0;
    const char *p = s;
    while (*p && cnt < maxout) {
        while (*p && !isdigit((unsigned char)*p) && *p != '-' && *p != '+') p++;
        if (!*p) break;
        int sign = 1;
        if (*p == '+') { p++; }
        else if (*p == '-') { sign = -1; p++; }
        int val = 0; int got = 0;
        while (*p && isdigit((unsigned char)*p)) { got = 1; val = val*10 + (*p - '0'); p++; }
        if (got) out[cnt++] = val * sign;
    }
    return cnt;
}

void clear_screen() {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

void open_image(const char *path) {
#ifdef _WIN32
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "start \"\" \"%s\"", path);
    system(cmd);
#elif __APPLE__
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "open \"%s\"", path);
    system(cmd);
#else
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "xdg-open \"%s\" 2>/dev/null &", path);
    system(cmd);
#endif
}

int validate_user_path(int *user_seq, int n, int start, int goal) {
    if (n <= 0) return 0;
    if (user_seq[0] != start) return 0;
    if (user_seq[n-1] != goal) return 0;
    for (int i = 0; i < n; ++i) {
        int node = user_seq[i];
        if (node <= 0 || node > MAX_NODES) return 0;
    }
    for (int i = 0; i + 1 < n; ++i) {
        int a = user_seq[i], b = user_seq[i+1];
        int found = 0;
        if (a >= 0 && a <= MAX_NODES && adj[a].nbr) {
            for (int j = 0; j < adj[a].cnt; ++j) {
                if (adj[a].nbr[j] == b) { found = 1; break; }
            }
        }
        if (!found) return 0;
    }
    return 1;
}

void ensure_default_admin() {
    Account a[MAX_USERS];
    int n = load_accounts(ADMIN_FILE, a, MAX_USERS);
    if (n == 0) {
        append_account(ADMIN_FILE, "admin", "admin");
        printf("No admin found. Created default admin: admin / admin\n");
    }
}

int login_prompt(const char *which, char *out_name) {
    char user[MAX_FIELD], pass[MAX_FIELD];
    printf("%s login\nUsername: ", which);
    if (!fgets(user, sizeof(user), stdin)) return 0;
    trim(user);
    printf("Password: ");
    if (!fgets(pass, sizeof(pass), stdin)) return 0;
    trim(pass);
    Account arr[MAX_USERS];
    int n = load_accounts((strcmp(which,"Admin")==0 ? ADMIN_FILE : USER_FILE), arr, MAX_USERS);
    for (int i = 0; i < n; ++i) {
        if (strcmp(arr[i].name, user) == 0 && strcmp(arr[i].pass, pass) == 0) {
            strcpy(out_name, arr[i].name);
            return 1;
        }
    }
    return 0;
}

void admin_menu(const char *admin_name) {
    while (1) {
        clear_screen();
        printf("\n=== ADMIN MENU (%s) ===\n", admin_name);
        printf("1) Add new admin\n2) Add new user\n3) List users\n4) Show / Edit maze config\n5) Logout\nChoose: ");
        char choice[32];
        if (!fgets(choice, sizeof(choice), stdin)) return;
        int ch = atoi(choice);
        if (ch == 1) {
            char name[MAX_FIELD], pass[MAX_FIELD];
            printf("New admin username: "); if(!fgets(name,sizeof(name),stdin)) continue; trim(name);
            if (strlen(name)==0) { printf("Cancelled.\n"); continue; }
            if (username_exists(ADMIN_FILE, name)) { printf("Admin exists.\n"); continue; }
            printf("Password: "); if(!fgets(pass,sizeof(pass),stdin)) continue; trim(pass);
            append_account(ADMIN_FILE, name, pass);
            printf("Admin added.\n");
        } else if (ch == 2) {
            char name[MAX_FIELD], pass[MAX_FIELD];
            printf("New user username: "); if(!fgets(name,sizeof(name),stdin)) continue; trim(name);
            if (strlen(name)==0) { printf("Cancelled.\n"); continue; }
            if (username_exists(USER_FILE, name)) { printf("User exists.\n"); continue; }
            printf("Password: "); if(!fgets(pass,sizeof(pass),stdin)) continue; trim(pass);
            append_account(USER_FILE, name, pass);
            printf("User added.\n");
            } else if (ch == 3) {
                system("cls");  // clear before showing users
                Account arr[MAX_USERS];
                int n = load_accounts(USER_FILE, arr, MAX_USERS);
                printf("=== REGISTERED USEwRS (%d) ===\n\n", n);
                for (int i = 0; i < n; ++i) {
                    printf(" %d) %s\n", i+1, arr[i].name);
            }
            press_enter_to_continue();
        } else if (ch == 4) {
            printf("\nCurrent maze config:\n");
            for (int i = 0; i < 4; ++i) {
                printf("Maze %d:\n  Image: %s\n  Edges: %s\n", i+1,
                       mazes[i].image[0] ? mazes[i].image : "(not set)",
                       mazes[i].edges[0] ? mazes[i].edges : "(not set)");
            }
            printf("Would you like to edit a maze? (y/n): ");
            char yn[8]; if(!fgets(yn,sizeof(yn),stdin)) continue; trim(yn);
            if (yn[0] == 'y' || yn[0] == 'Y') {
                printf("Enter maze number (1-4): ");
                char mbuf[8]; if(!fgets(mbuf,sizeof(mbuf),stdin)) continue;
                int mi = atoi(mbuf);
                if (mi < 1 || mi > 4) { printf("Invalid.\n"); continue; }
                mi--;
                printf("Enter new image path (leave blank to keep current):\nCurrent: %s\n> ",
                       mazes[mi].image[0] ? mazes[mi].image : "(not set)");
                char tmp[MAX_FIELD]; if(!fgets(tmp,sizeof(tmp),stdin)) continue; trim(tmp);
                if (strlen(tmp) > 0) strncpy(mazes[mi].image, tmp, MAX_FIELD-1);
                printf("Enter new edges file path (leave blank to keep current):\nCurrent: %s\n> ",
                       mazes[mi].edges[0] ? mazes[mi].edges : "(not set)");
                if(!fgets(tmp,sizeof(tmp),stdin)) continue; trim(tmp);
                if (strlen(tmp) > 0) strncpy(mazes[mi].edges, tmp, MAX_FIELD-1);
                save_config();
                printf("Maze %d updated and saved.\n", mi+1);
            }
        } else if (ch == 5) {
            printf("Logging out admin.\n"); break;
        } else {
            printf("Invalid selection.\n");
        }
    }
}

void user_menu(const char *user_name) {
    while (1) {
        clear_screen();
        printf("\n=== USER MENU (%s) ===\n", user_name);
        printf("1) Choose maze and answer\n2) Logout\nChoose: ");
        char choice[32];
        if (!fgets(choice, sizeof(choice), stdin)) return;
        int ch = atoi(choice);
        if (ch == 1) {
            printf("Choose maze (1-4):\n");
            for (int i = 0; i < 4; ++i) printf(" %d) %s\n", i+1, mazes[i].image[0] ? mazes[i].image : "(image not set)");
            char mb[8]; if (!fgets(mb, sizeof(mb), stdin)) return;
            int mi = atoi(mb);
            if (mi < 1 || mi > 4) { printf("Invalid maze.\n"); press_enter_to_continue(); continue; }
            mi--;
            if (!mazes[mi].image[0] || !mazes[mi].edges[0]) {
                printf("Maze %d is missing image or edges path. Contact admin.\n", mi+1);
                press_enter_to_continue();
                continue;
            }
            printf("Opening image: %s\n", mazes[mi].image);
            open_image(mazes[mi].image);
            printf("Loading edges from: %s\n", mazes[mi].edges);
            int maxnode = 0, start = -1, goal = -1, edgecount = 0;
            if (!load_edges(mazes[mi].edges, &maxnode, &start, &goal, &edgecount)) {
                printf("Could not open edges file '%s'. Ensure it exists and is readable.\n", mazes[mi].edges);
                press_enter_to_continue();
                continue;
            }
            if (maxnode <= 0) {
                printf("No nodes found in edges file.\n"); press_enter_to_continue(); continue;
            }
            if (start <= 0 || goal <= 0) {
                int s = 1000000, g = -1;
                for (int n = 1; n <= maxnode; ++n) {
                    if (adj[n].cnt > 0) {
                        if (n < s) s = n;
                        if (n > g) g = n;
                    }
                }
                start = (s==1000000? 1 : s);
                goal = (g==-1? maxnode : g);
                printf("Start/goal not in file; using start=%d goal=%d\n", start, goal);
            } else {
                printf("Using start=%d goal=%d (from file comments)\n", start, goal);
            }

            for (int i = 0; i <= maxnode; ++i) { visited[i] = 0; parent[i] = 0; }
            visit_count = 0;
            int found = dfs_recursive(start, goal);
            int patharr[MAX_PATH_LEN];
            int plen = 0;
            if (found) {
                plen = reconstruct_path(start, goal, patharr, MAX_PATH_LEN);
                if (plen <= 0) {
                    printf("Path reconstruction failed.\n");
                    press_enter_to_continue();
                    continue;
                }
            } else {
                printf("DFS did not find a path from %d to %d.\n", start, goal);
                press_enter_to_continue();
                /* still allow user to enter answer if you want; current flow continues to prompt */
            }

            printf("Enter your answer (comma-separated numbers). Example: 1,7,8,9,15 ...\n> ");
            char ansline[MAX_LINE];
            if (!fgets(ansline, sizeof(ansline), stdin)) return;
            trim(ansline);
            int user_seq[MAX_PATH_LEN];
            int user_n = parse_sequence(ansline, user_seq, MAX_PATH_LEN);
            if (user_n <= 0) {
                printf("Cannot parse your input.\n");
                press_enter_to_continue();
                continue;
            }
            if (found) {
                printf("DFS-computed path (%d nodes):\n", plen);
                for (int i = 0; i < plen; ++i) {
                    printf("%d", patharr[i]);
                    if (i+1 < plen) printf(",");
                }
                printf("\n");
                int valid = validate_user_path(user_seq, user_n, start, goal);
                if (valid) {
                    printf("Accepted: your sequence is a valid path from %d to %d.\n", start, goal);
                    if (found) {
                        printf("DFS-computed path (%d nodes):\n", plen);
                        for (int i = 0; i < plen; ++i) {
                            printf("%d", patharr[i]);
                            if (i+1 < plen) printf(",");
                        }
                        printf("\n");
                    }
                    press_enter_to_continue();
                } else {
                    printf("Invalid path: the sequence is not a valid path in the maze graph.\n");
                    if (found) {
                        printf("DFS-computed path (%d nodes):\n", plen);
                        for (int i = 0; i < plen; ++i) {
                            printf("%d", patharr[i]);
                            if (i+1 < plen) printf(",");
                        }
                        printf("\n");
                    }
                    press_enter_to_continue();
                }

            } else {
                printf("No DFS path was found; cannot validate answer automatically.\n");
                press_enter_to_continue();
            }
        } else if (ch == 2) {
            printf("Logging out user.\n"); break;
        } else {
            printf("Invalid.\n"); press_enter_to_continue();
        }
    }
}


int main(void) {
    for (int i = 0; i <= MAX_NODES; ++i) { adj[i].nbr = NULL; adj[i].cap = adj[i].cnt = 0; }
    write_default_config_if_missing();
    load_config();
    ensure_default_admin();

    while (1) {
        clear_screen();
        printf("\n=== MAIN MENU ===\n");
        printf("1) Admin login\n2) User login\n3) Exit\nChoose: ");
        char buf[64];
        if (!fgets(buf, sizeof(buf), stdin)) break;
        int ch = atoi(buf);
        if (ch == 1) {
            char name[MAX_FIELD];
            if (login_prompt("Admin", name)) admin_menu(name);
            else { printf("Invalid admin credentials.\n"); getchar(); }
        } else if (ch == 2) {
            char name[MAX_FIELD];
            if (login_prompt("User", name)) user_menu(name);
            else { printf("Invalid user credentials.\n"); getchar(); }
        } else if (ch == 3) {
            printf("Goodbye.\n"); break;
        } else {
            printf("Invalid selection.\n");
        }
    }

    for (int i = 0; i <= MAX_NODES; ++i) if (adj[i].nbr) free(adj[i].nbr);
    return 0;
}
