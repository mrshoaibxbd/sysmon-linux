#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/statvfs.h>

typedef struct {
    float cpu_temp;
    float cpu_usage;     
    long prev_idle;      
    long prev_total;     
    int bat_capacity;
    char bat_status[32];
    long mem_total;      
    long mem_available;  
    float root_total_gb; 
    float root_used_gb;  
    float home_total_gb; 
    float home_used_gb;  
    unsigned long long prev_rx; 
    unsigned long long prev_tx;
    float rx_speed_kb;
    float tx_speed_kb;
} SystemData;

SystemData sys_data = {0};

typedef struct {
    GtkWidget *cpu_val;
    GtkWidget *ram_val;
    GtkWidget *root_val;
    GtkWidget *home_val;
    GtkWidget *net_dl_val;
    GtkWidget *net_ul_val;
    GtkWidget *bat_val;
} UILabels;

UILabels app_labels;

void read_hardware_data(SystemData *data);
gboolean update_gui(gpointer data);
gboolean hide_splash_start_monitor(gpointer stack);
void format_network_speed(float speed_kb, char *buffer);
void add_modern_row(GtkGrid *grid, int row, const char *icon_and_name, GtkWidget **val_label_ptr);
void apply_css();

int main(int argc, char *argv[]) {
    gtk_init(&argc, &argv);
    apply_css(); // Load our custom aesthetics

    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "Sysmon (Linux)");
    // Slightly wider window to accommodate the new left/right split
    gtk_window_set_default_size(GTK_WINDOW(window), 380, 280);
    gtk_window_set_resizable(GTK_WINDOW(window), FALSE);
    gtk_window_set_keep_above(GTK_WINDOW(window), TRUE);
    // Add an empty border around the inside of the window so text doesn't touch the edges
    gtk_container_set_border_width(GTK_CONTAINER(window), 15);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(stack), 600);
    gtk_container_add(GTK_CONTAINER(window), stack);

    GtkWidget *splash_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_valign(splash_box, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(splash_box, GTK_ALIGN_CENTER);
    
    GtkWidget *splash_lbl = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(splash_lbl), "<span size='xx-large' weight='heavy'>SysMon</span>\n<span alpha='70%'><i>made by Shoaib Mahmud</i></span>");
    gtk_label_set_justify(GTK_LABEL(splash_lbl), GTK_JUSTIFY_CENTER);
    
    gtk_box_pack_start(GTK_BOX(splash_box), splash_lbl, TRUE, TRUE, 0);
    gtk_stack_add_named(GTK_STACK(stack), splash_box, "splash");

    GtkWidget *grid = gtk_grid_new();
    // Fill the available window space
    gtk_widget_set_halign(grid, GTK_ALIGN_FILL);
    gtk_widget_set_valign(grid, GTK_ALIGN_CENTER);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 12); // Slightly more breathing room

    // Building the new modern rows
    add_modern_row(GTK_GRID(grid), 0, "⚙  CPU", &app_labels.cpu_val);
    add_modern_row(GTK_GRID(grid), 1, "▤  RAM", &app_labels.ram_val);
    add_modern_row(GTK_GRID(grid), 2, "🖴  ROOT", &app_labels.root_val);
    add_modern_row(GTK_GRID(grid), 3, "🖴  HOME", &app_labels.home_val);
    add_modern_row(GTK_GRID(grid), 4, "🌐  NET (↓)", &app_labels.net_dl_val);
    add_modern_row(GTK_GRID(grid), 5, "🌐  NET (↑)", &app_labels.net_ul_val);
    add_modern_row(GTK_GRID(grid), 6, "⚡  BAT", &app_labels.bat_val);

    gtk_stack_add_named(GTK_STACK(stack), grid, "main");

    gtk_widget_show_all(window);
    g_timeout_add(2000, hide_splash_start_monitor, stack);

    gtk_main();
    return 0;
}

// --- My Custom Architectural Layout ---
void add_modern_row(GtkGrid *grid, int row, const char *icon_and_name, GtkWidget **val_label_ptr) {
    // 1. The Left Side (Parameter Name)
    GtkWidget *name_lbl = gtk_label_new(NULL);
    // Use alpha to dim the text slightly, making the white numbers pop more
    char markup_name[128];
    sprintf(markup_name, "<span alpha='75%%' weight='bold'>%s</span>", icon_and_name);
    gtk_label_set_markup(GTK_LABEL(name_lbl), markup_name);
    gtk_widget_set_halign(name_lbl, GTK_ALIGN_START); 
    
    // 2. The Right Side (Values)
    GtkWidget *val_lbl = gtk_label_new("-");
    // Anchor text to the right
    gtk_widget_set_halign(val_lbl, GTK_ALIGN_END); 
    // CRITICAL: Tell GTK this label should expand horizontally to push itself to the far right edge
    gtk_widget_set_hexpand(val_lbl, TRUE); 
    *val_label_ptr = val_lbl; 

    // Attach to grid (No colon column anymore)
    gtk_grid_attach(grid, name_lbl, 0, row, 1, 1);
    gtk_grid_attach(grid, val_lbl, 1, row, 1, 1);
}

// --- CSS Engine ---
void apply_css() {
    GtkCssProvider *cssProvider = gtk_css_provider_new();
    // Force the grid labels to vertically center, and ensure the UI looks clean
    gtk_css_provider_load_from_data(cssProvider,
        "label { padding: 2px 0px; }", -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(cssProvider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}

gboolean hide_splash_start_monitor(gpointer stack_ptr) {
    GtkStack *stack = GTK_STACK(stack_ptr);
    gtk_stack_set_visible_child_name(stack, "main");
    update_gui(NULL);
    g_timeout_add(2000, update_gui, NULL);
    return G_SOURCE_REMOVE; 
}

gboolean update_gui(gpointer data) {
    read_hardware_data(&sys_data);

    float ram_total_gb = sys_data.mem_total / (1024.0 * 1024.0);
    float ram_avail_gb = sys_data.mem_available / (1024.0 * 1024.0);
    float ram_used_gb = ram_total_gb - ram_avail_gb;

    char rx_str[32], tx_str[32], buffer[128];
    format_network_speed(sys_data.rx_speed_kb, rx_str);
    format_network_speed(sys_data.tx_speed_kb, tx_str);

    // Notice we pad the strings with spaces so the right edges are perfectly flush
    sprintf(buffer, "<tt>%5.1f%% (%5.1f°C)</tt>", sys_data.cpu_usage, sys_data.cpu_temp);
    gtk_label_set_markup(GTK_LABEL(app_labels.cpu_val), buffer);

    sprintf(buffer, "<tt>%5.2f / %5.2f GB</tt>", ram_used_gb, ram_total_gb);
    gtk_label_set_markup(GTK_LABEL(app_labels.ram_val), buffer);

    sprintf(buffer, "<tt>%5.2f / %5.2f GB</tt>", sys_data.root_used_gb, sys_data.root_total_gb);
    gtk_label_set_markup(GTK_LABEL(app_labels.root_val), buffer);

    sprintf(buffer, "<tt>%5.2f / %5.2f GB</tt>", sys_data.home_used_gb, sys_data.home_total_gb);
    gtk_label_set_markup(GTK_LABEL(app_labels.home_val), buffer);

    sprintf(buffer, "<tt>%12s</tt>", rx_str);
    gtk_label_set_markup(GTK_LABEL(app_labels.net_dl_val), buffer);

    sprintf(buffer, "<tt>%12s</tt>", tx_str);
    gtk_label_set_markup(GTK_LABEL(app_labels.net_ul_val), buffer);

    sprintf(buffer, "<tt>%3d%% [%s]</tt>", sys_data.bat_capacity, sys_data.bat_status);
    gtk_label_set_markup(GTK_LABEL(app_labels.bat_val), buffer);

    return G_SOURCE_CONTINUE; 
}

void format_network_speed(float speed_kb, char *buffer) {
    if (speed_kb >= 1024.0) {
        sprintf(buffer, "%.2f MB/s", speed_kb / 1024.0);
    } else {
        sprintf(buffer, "%.1f KB/s", speed_kb);
    }
}

void read_hardware_data(SystemData *data) {
    FILE *fp_temp = fopen("/sys/class/thermal/thermal_zone0/temp", "r");
    if (fp_temp != NULL) {
        int raw_temp;
        fscanf(fp_temp, "%d", &raw_temp);
        data->cpu_temp = raw_temp / 1000.0; 
        fclose(fp_temp);
    }

    FILE *fp_stat = fopen("/proc/stat", "r");
    if (fp_stat != NULL) {
        char line[256];
        fgets(line, sizeof(line), fp_stat);
        fclose(fp_stat);
        long user, nice, system, idle, iowait, irq, softirq;
        sscanf(line, "cpu %ld %ld %ld %ld %ld %ld %ld", &user, &nice, &system, &idle, &iowait, &irq, &softirq);
        long current_idle = idle + iowait;
        long current_non_idle = user + nice + system + irq + softirq;
        long current_total = current_idle + current_non_idle;
        long total_delta = current_total - data->prev_total;
        long idle_delta = current_idle - data->prev_idle;
        if (data->prev_total != 0 && total_delta != 0) {
            data->cpu_usage = (float)(total_delta - idle_delta) / total_delta * 100.0;
        }
        data->prev_idle = current_idle;
        data->prev_total = current_total;
    }

    FILE *fp_cap = fopen("/sys/class/power_supply/BAT0/capacity", "r");
    if (fp_cap != NULL) {
        fscanf(fp_cap, "%d", &(data->bat_capacity));
        fclose(fp_cap);
    }
    FILE *fp_stat_bat = fopen("/sys/class/power_supply/BAT0/status", "r");
    if (fp_stat_bat != NULL) {
        fgets(data->bat_status, 32, fp_stat_bat);
        fclose(fp_stat_bat);
        data->bat_status[strcspn(data->bat_status, "\n")] = 0; 
    }

    FILE *fp_mem = fopen("/proc/meminfo", "r");
    if (fp_mem != NULL) {
        char line[256];
        while (fgets(line, sizeof(line), fp_mem)) {
            if (sscanf(line, "MemTotal: %ld kB", &(data->mem_total)) == 1) continue;
            if (sscanf(line, "MemAvailable: %ld kB", &(data->mem_available)) == 1) continue;
        }
        fclose(fp_mem);
    }

    struct statvfs vfs_root, vfs_home;
    if (statvfs("/", &vfs_root) == 0) {
        unsigned long long total = (unsigned long long)vfs_root.f_blocks * vfs_root.f_frsize;
        unsigned long long free = (unsigned long long)vfs_root.f_bfree * vfs_root.f_frsize;
        data->root_total_gb = total / (1024.0 * 1024.0 * 1024.0);
        data->root_used_gb = (total - free) / (1024.0 * 1024.0 * 1024.0);
    }
    if (statvfs("/home", &vfs_home) == 0) {
        unsigned long long total = (unsigned long long)vfs_home.f_blocks * vfs_home.f_frsize;
        unsigned long long free = (unsigned long long)vfs_home.f_bfree * vfs_home.f_frsize;
        data->home_total_gb = total / (1024.0 * 1024.0 * 1024.0);
        data->home_used_gb = (total - free) / (1024.0 * 1024.0 * 1024.0);
    }

    FILE *fp_net = fopen("/proc/net/dev", "r");
    if (fp_net != NULL) {
        char line[256];
        unsigned long long current_rx = 0;
        unsigned long long current_tx = 0;
        fgets(line, sizeof(line), fp_net);
        fgets(line, sizeof(line), fp_net);
        while (fgets(line, sizeof(line), fp_net)) {
            char iface[32];
            unsigned long long rx, tx, dummy;
            if (sscanf(line, "%s %llu %llu %llu %llu %llu %llu %llu %llu %llu", 
                iface, &rx, &dummy, &dummy, &dummy, &dummy, &dummy, &dummy, &dummy, &tx) >= 10) {
                if (strncmp(iface, "lo:", 3) != 0) {
                    current_rx += rx;
                    current_tx += tx;
                }
            }
        }
        fclose(fp_net);
        if (data->prev_rx != 0) {
            data->rx_speed_kb = ((current_rx - data->prev_rx) / 2.0) / 1024.0;
            data->tx_speed_kb = ((current_tx - data->prev_tx) / 2.0) / 1024.0;
        }
        data->prev_rx = current_rx;
        data->prev_tx = current_tx;
    }
}
