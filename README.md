# ntws — Simulador de redes IPv4

> Simulador de redes IPv4 por línea de comandos escrito en **C++17** usando únicamente la biblioteca estándar (sin librerías externas ni sockets).

Permite calcular subredes CIDR, consultar tablas de enrutamiento con *Longest-Prefix-Match* (LPM), validar topologías definidas en archivos `.net` y simular el envío recursivo de paquetes (`ping` y `traceroute`) con control de TTL y latencia.

---

## Requisitos

* **Compilador:** `g++` con soporte C++17
* **Shell:** `bash` (y opcionalmente `zsh` funciona con su autocompletado)
* **Utilidades POSIX/GNU estándar:** `find`, `sort`, `mkdir`, `diff`, `install`

*(Consulta [DEPENDENCIES.md](DEPENDENCIES.md) y [versions.txt](versions.txt) para ver las versiones probadas.)*

---

## Compilación e instalación

### Opción 1: Ejecución local (flujo estándar del proyecto y evaluación)

1. Inicializar y compilar (`build/ntws`) sin instalar archivos globales:

```bash
./init.sh
./make.sh      # equivalente a ./compile.sh
```

2. Ejecutar directamente mediante `./run.sh` (o `./build/ntws`):

```bash
./run.sh --help
./run.sh -s 192.168.1.42/24
```

*(Opcional)* Para habilitar el comando `ntws` y el autocompletado con `<TAB>` únicamente en la sesión actual de Bash/Zsh:

```bash
source completions/setup.sh
```

### Opción 2: Instalación en el sistema (uso general)

Para compilar e instalar `ntws` y su autocompletado (Bash/Zsh) en `~/.local` (o `/usr/local` si se ejecuta como `root`, configurable con `--prefix`):

```bash
./install.sh
```

Para desinstalar:

```bash
./install.sh --uninstall
```

---

## Uso rápido

```text
ntws -h | --help
ntws -s | --subnet <ip/prefix>
ntws -R | --routes [-f <file.net>] [<file.net>] <router>
ntws -r | --route  [-f <file.net>] [<file.net>] <router> <dest_ip>
ntws -p | --ping   [-f <file.net>] [<file.net>] <src_router> <dest_ip> [ttl | -T <ttl>]
ntws -t | --trace  [-f <file.net>] [<file.net>] <src_router> <dest_ip> [max_ttl | -m <max_ttl>]
```

### Flags disponibles

| Flag | Descripción |
| :--- | :--- |
| `-s`, `--subnet` | Calcula red, máscara, broadcast, rango de hosts utilizables, clase (`A`–`E`) y multicast |
| `-R`, `--routes` | Muestra la tabla de enrutamiento de un router |
| `-r`, `--route` | Busca la ruta ganadora para `<dest_ip>` usando *Longest-Prefix-Match* |
| `-p`, `--ping` | Simula el reenvío de un paquete con TTL inicial (por defecto `64`) |
| `-t`, `--trace` | Emula `traceroute` enviando sondas desde `TTL=1` hasta `max_ttl` (por defecto `30`) |
| `-f`, `--file` | Especifica explícitamente el archivo `.net` de topología |
| `-T`, `--ttl` | TTL inicial para `-p` / `--ping` |
| `-m`, `--max-ttl` | TTL máximo para `-t` / `--trace` |
| `-h`, `--help` | Muestra la ayuda |

### Ejemplos

```bash
# Cálculo CIDR
ntws -s 192.168.1.42/24

# Inspeccionar tabla de rutas y consulta LPM
ntws -R examples/linear.net R1
ntws -r examples/linear.net R1 192.168.2.50

# Simular ping y traceroute
ntws -p examples/linear.net R1 192.168.2.1
ntws -p examples/linear.net R1 192.168.2.1 -T 1
ntws -t examples/linear.net R1 192.168.2.1
ntws -t examples/lpm_loop.net R1 172.16.5.42 -m 4
```

Con `completions/setup.sh` activo, pulsar `<TAB>` autocompleta flags, archivos `*.net`, nombres de routers e IPs declaradas en el archivo seleccionado.

---

## Formato de archivos `.net`

Los archivos de topología se leen línea tras línea (`#` inicia comentarios):

```text
# 1. Declarar routers
router R1
router R2

# 2. Asignar interfaces (agrega automáticamente la ruta conectada)
iface R1 eth0 192.168.1.1/24
iface R1 eth1 10.0.0.1/30
iface R2 eth0 10.0.0.2/30

# 3. Conectar interfaces con latencia opcional en ms (por defecto: 1)
link R1:eth1 R2:eth0 5

# 4. Definir rutas estáticas
route R1 192.168.2.0/24 10.0.0.2 eth1
```

---

## Pruebas

Para compilar y ejecutar las pruebas unitarias, end-to-end (`examples/*.expected`), CLI y autocompletado en Bash/Zsh:

```bash
./tests/run_all.sh
```

---

## Estructura del proyecto

```text
.
├── compile.sh / make.sh / init.sh / run.sh   # Scripts de compilación y ejecución
├── install.sh                                # Instalador en ~/.local o /usr/local
├── INFORME.md                                # Informe técnico del proyecto
├── completions/                              # Autocompletado para Bash y Zsh
├── examples/                                 # Topologías .net y salidas esperadas
├── src/
│   ├── main.cpp                              # CLI y despacho por flags
│   ├── Net/                                  # IPv4 y aritmética CIDR
│   ├── Routing/                              # Tabla de rutas y LPM
│   └── Topology/                             # Parser .net y simulador TTL
└── tests/                                    # Tests unitarios (C++) y de CLI/shell
```
