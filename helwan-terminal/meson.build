project('helwan-terminal', 'c',
  version : '0.2.0',
  default_options : ['c_std=gnu11', 'warning_level=1'])

# المكتبات المطلوبة
gtk_dep = dependency('gtk+-3.0', version: '>=3.22')
vte_dep = dependency('vte-2.91', version: '>=0.50.0', required: true)
gio_dep = dependency('gio-unix-2.0')

datadir = get_option('prefix') / get_option('datadir')

add_project_arguments(
  '-DHELWAN_VERSION="@0@"'.format(meson.project_version()),
  '-DHELWAN_DATADIR="@0@"'.format(datadir),
  language : 'c')

source_files = [
  'src/main.c',
  'src/config.c',
  'src/themes.c',
  'src/terminal_window.c',
  'src/tabs.c',
  'src/key_events.c',
  'src/mouse_events.c',
  'src/font_settings.c',
  'src/about.c',
  'src/preferences.c'
]

# بناء البرنامج
executable('helwan-terminal',
  source_files,
  dependencies : [gtk_dep, vte_dep, gio_dep],
  install : true)

# تثبيت الإعدادات
install_data(
  'data/helwan-terminal.gschema.xml',
  install_dir : join_paths(get_option('datadir'), 'glib-2.0', 'schemas')
)

# تثبيت ملف .desktop
install_data(
  'data/helwan-terminal.desktop',
  install_dir : join_paths(get_option('datadir'), 'applications')
)

# تثبيت الأيقونة
install_data(
  'data/icons/hicolor/64x64/apps/helwan-terminal.png',
  install_dir : join_paths(get_option('datadir'), 'icons', 'hicolor', '64x64', 'apps'),
  rename : 'helwan-terminal.png'
)

# سكربت الأوامر الموحد: يكتشف مدير الحزم تلقائياً (pacman/apt/dnf/zypper/apk/xbps)
install_data(
  'data/helwan-commands.sh',
  install_dir : join_paths(get_option('datadir'), 'helwan-terminal')
)
