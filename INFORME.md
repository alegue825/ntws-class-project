# Informe de proyecto: `ntws` (Simulador de redes IPv4)

`ntws` es un simulador de redes IPv4 por línea de comandos escrito en C++17 utilizando únicamente la biblioteca estándar y herramientas básicas de GNU/Linux. Permite calcular subredes CIDR, consultar tablas de enrutamiento con *Longest-Prefix-Match* (LPM), validar topologías definidas en archivos `.net` y simular el reenvío de paquetes (`ping` y `traceroute`) con control de TTL y latencia.

---

## 1. Filosofía y división del problema

El problema principal consiste en modelar cómo un conjunto de routers decide hacia dónde reenviar un paquete IPv4 sin necesidad de emplear sockets o paquetes reales. Intentar resolver esto en un solo archivo rápidamente vuelve difícil distinguir errores de parseo de texto, errores aritméticos en máscaras y errores en la lógica de salto entre routers.

Siguiendo la idea de modularizar vista a lo largo del cursom, separamos el simulador en cuatro bloques con dependencias en un solo sentido:

1. **Aritmética de direcciones (`src/Net/`):** todo lo que solo depende de bits y números (IPv4 y CIDR), sin saber nada sobre routers ni archivos.
2. **Decisión de rutas (`src/Routing/`):** tablas de enrutamiento y selección de la mejor ruta (LPM) usando los tipos de `Net`.
3. **Topología y simulación (`src/Topology/`):** lectura de archivos `.net`, validación de conexiones entre routers y simulación recursiva de paquetes con TTL.
4. **Interfaz de comandos (`src/main.cpp`):** lectura de argumentos desde terminal (`argc`/`argv`), manejo de errores hacia el usuario y formato de salida.

Al mantener las capas inferiores independientes de las superiores, se puede probar cada parte por separado y evitar que cambios en el formato de salida o en las flags del CLI afectaran la lógica de enrutamiento.

---

## 2. Arquitectura y semántica

El proyecto se organiza de la siguiente manera:

```text
.
├── init.sh / compile.sh / make.sh / run.sh   # Scripts requeridos para compilar y ejecutar
├── install.sh                                # Instalador opcional en ~/.local o /usr/local
├── DEPENDENCIES.md / versions.txt            # Entorno y versiones probadas
├── completions/                              # Autocompletado para Bash y Zsh
├── examples/                                 # Topologías .net y salidas esperadas (.expected)
├── src/
│   ├── main.cpp                              # CLI y despacho de comandos
│   ├── Net/                                  # ipv4.{hpp,cpp}, cidr.{hpp,cpp}
│   ├── Routing/                              # table.{hpp,cpp}
│   └── Topology/                             # parser.{hpp,cpp}, sim.{hpp,cpp}
└── tests/                                    # Pruebas unitarias en C++ y pruebas de CLI/shell
```

### Semántica de los módulos en `src/`

- **`src/Net/` (`ipv4.{hpp,cpp}`, `cidr.{hpp,cpp}`):** implementa el modelo de direccionamiento IPv4 descrito en el RFC 791 y la aritmética CIDR del RFC 4632 (Fuller & Li, 2006). Una dirección `IPv4` guarda sus 4 octetos empaquetados en un `unsigned int` de 32 bits, rechazando entradas mal formadas como ceros a la izquierda u octetos fuera de del rango. Sobre eso, `cidr.cpp` calcula las máscaras de subred, dirección de red, broadcast, rango de hosts utilizables y pertenencia de una IP a un bloque `ip/prefijo`, que aunque obsoleto, funciona bien para familiarizar principiantes.
- **`src/Routing/` (`table.{hpp,cpp}`):** modela la tabla de enrutamiento de un router (`RoutingTable`). Cuando se inserta una ruta, su destino se normaliza a la dirección de red correspondiente (por ejemplo, `10.1.2.99/24` pasa a `10.1.2.0/24`). La búsqueda aplica *Longest-Prefix-Match* según las reglas de reenvío de routers IPv4 del RFC 1812: gana el prefijo más específico y, en caso de empate en longitud de prefijo, tienen prioridad las rutas directamente conectadas frente a las estáticas.
- **`src/Topology/` (`parser.{hpp,cpp}`, `sim.{hpp,cpp}`):** `parser.cpp` interpreta archivos `.net` línea por línea (`router`, `iface`, `link`, `route` y comentarios `#`). Al declarar una interfaz se agrega automáticamente su ruta conectada, y al declarar un enlace se valida que ambas interfaces existan, no estén ya conectadas, pertenezcan a la misma subred y tengan IPs distintas. Por su parte, `sim.cpp` simula `ping` reenviando recursivamente paquetes entre routers vecinos mientras decrementa el TTL y suma la latencia en "milisegundos", y construye `traceroute` enviando sondas sucesivas desde `TTL = 1` hasta `max_ttl`.
- **`src/main.cpp`:** traduce las flags de la CLI (`-s`, `-R`, `-r`, `-p`, `-t`, `-f`, `-T`, `-m`, `-h`) en llamadas a los módulos anteriores, controla combinaciones inválidas de opciones y captura las excepciones para imprimir mensajes claros en `stderr`.

### Scripts, ejemplos y autocompletado

Para cumplir con las especificaciones de entrega se incluyeron `init.sh`, `compile.sh`, `make.sh` (que delega en `compile.sh` para no duplicar comandos de compilación) y `run.sh` (con documentación en `--help`). Adicionalmente, como extra, se incluye `install.sh` para poder instalar `ntws` como un comando habitual en `~/.local/bin` (o `/usr/local/bin`) junto con sus scripts de autocompletado en `completions/`, que leen el archivo `.net` indicado en la terminal para sugerir nombres de routers e IPs al pulsar `<TAB>`.

---

## 3. Decisiones de diseño y abstracciones aprendidas

Comparado con los ejercicios de clase, este proyecto obligó a tomar decisiones concretas de diseño e incorporar herramientas que antes no habíamos usado:

- **Cabeceras `.hpp`/`.cpp` frente a módulos C++20:** en el ejemplo `Graph` de clase se usaron módulos C++20 (`.cppm`) con CMake y Ninja. Para `ntws` decidimos usar el esquema clásico de `.hpp` con `#pragma once` y `.cpp` compilados directamente con `g++ -Isrc`, lo que eliminó la necesidad de configurar un sistema de build externo y simplificó compilar pruebas individuales. También aprendimos a marcar funciones internas como `static` en los `.cpp` y a evitar `using namespace std;` en los `.hpp`, practica que también se había visto en clase.
- **Empaquetado en `unsigned int` y operaciones de bits:** en lugar de guardar una IP como texto o como un vector de 4 enteros, empaquetarla en 32 bits permite calcular máscaras y pertenencia a subred con `&`, `|`, `~`, `<<` y `>>`. Usamos `unsigned int` por consistencia con los tipos básicos trabajados en el curso (en Linux x86_64 ocupa 32 bits), aunque para portabilidad estricta sería mejor migrarlo a `uint32_t` de `<cstdint>`.
- **Lectura de archivos y flujos de texto (`<fstream>`, `<sstream>`):** aprendimos a leer archivos con `ifstream` y `rdbuf()`, y a procesar líneas con `getline` e `istringstream` consultando la documentación estándar de C++ (cppreference). Separar la lectura desde disco (`parse_topology_file`) del análisis sobre texto (`parse_topology_text`) hizo mucho más sencillo escribir pruebas unitarias en memoria.
- **Excepciones, `enum` y referencias mutables:** en lugar de devolver códigos numéricos difíciles de rastrear o usar punteros crudos para modificar parámetros, empleamos `std::runtime_error` para errores de validación, `enum` (`ForwardStatus`, `Action`) para modelar estados discretos y referencias no constantes (`RoutingTable&`, `vector<Hop>&`) para actualizar estructuras de forma segura.
- **Integración con el shell de Linux:** implementar el parseo de `argc`/`argv` en `main.cpp`, separar `stdout` (`cout`) de `stderr` (`cerr`), manejar códigos de salida (`0` y `1`) y escribir los scripts de autocompletado siguiendo los manuales de Bash y Zsh nos permitió entender cómo funciona un comando de terminal completo más allá del código C++.

---

## 4. Pruebas

En los ejercicios anteriores verificábamos resultados imprimiendo con `cout` y revisándolos manualmente. Para `ntws` armamos una suite automatizada ejecutable con `./tests/run_all.sh` que cubre tres frentes:

- **Pruebas unitarias en C++ (`<cassert>`):** `tests/test_net.cpp` comprueba octetos, clases, multicast, subredes `/24` y `/30`, los casos extremos `/32` y `/0`, y cadenas inválidas. `tests/test_routing.cpp` inserta rutas fuera de orden para asegurar que siempre gane el prefijo más largo y que las rutas conectadas desempaten sobre las estáticas. `tests/test_topology.cpp` prueba una topología lineal de 3 routers (ping local, a vecino, a router remoto, a LAN remota, TTL insuficiente y sin ruta), bucles de enrutamiento y errores del parser.
- **Pruebas *end-to-end* con salidas esperadas:** `run_all.sh` ejecuta el binario compilado sobre `examples/linear.net` y `examples/lpm_loop.net` y compara la salida exacta contra `examples/*.expected` usando `diff`.
- **Pruebas de CLI y autocompletado (`tests/test_cli.sh`):** valida que las flags mal combinadas (como `-T` con `--trace`) o los argumentos faltantes fallen con código distinto de cero, y comprueba que el autocompletado en Bash y Zsh sugiera las flags, routers e IPs esperados.

---

## 5. Desafíos encontrados

- **Desplazamiento de 32 bits y desbordamiento de enteros:** en C++, desplazar un entero de 32 bits por 32 posiciones es *Undefined Behavior!* (Gracias, profesor Enzo), lo cual ocurría al calcular la máscara de `/0`. Además, calcular 2<sup>32</sup> para los hosts utilizables de `/0` desborda un `int` de 32 bits. Hubo que manejar `prefix == 0` como caso especial, usar `long long` (`1LL << (32 - c.prefix)`) en `usable_hosts` y agregar chequeos contra `INT_MAX` al convertir argumentos numéricos (`parse_positive_int` en `main.cpp`).
- **Mensajes de error con número de línea en el parser:** varias funciones auxiliares ya incluían `Line X:` en sus excepciones, mientras que las funciones de `Net` no conocían el número de línea. En `parse_topology_text` tuvimos que capturar `runtime_error` y comprobar si el mensaje ya empezaba con `"Line "` para no duplicar el prefijo.
- **Bucles de enrutamiento en la simulación recursiva:** nuestra función `forward_recursive` no mantiene una lista de routers visitados para detectar ciclos; la terminación ante bucles (`R1 -> R2 -> R1`) depende completamente de decrementar el TTL en cada salto y cortar cuando llega a `0` (`STATUS_TTL_EXCEEDED`), tal como ocurre en redes reales.
- **Autocompletado en Zsh tras instalar el comando:** al instalar `ntws` en `~/.local/bin`, Zsh mostraba `_ntws: function definition file not found` al pulsar `<TAB>` porque `~/.zcompdump` conservaba una referencia vieja a `_ntws` mientras el directorio de autocompletado no estaba en `fpath`. Esto nos llevó a crear `install.sh` copiando `_ntws` en `~/.local/share/zsh/site-functions/` y agregando esa ruta a `fpath` antes de `compinit` en `~/.zshrc`.

---

## 6. Limitaciones actuales y trabajo a futuro

### Qué no funciona o queda fuera del alcance actual
- **Solo IPv4:** no hay soporte para direcciones IPv6 (128 bits).
- **Rutas únicamente estáticas y sin balanceo de carga (ECMP):** todas las rutas no conectadas deben escribirse manualmente en el archivo `.net`; no existen métricas, costos ni protocolos dinámicos.
- **Búsqueda lineal *O(N)* en la tabla de rutas:** `longest_prefix_match` recorre todo el vector de rutas en cada salto. Funciona bien para topologías pequeñas o medianas, pero no escala a tablas grandes de Internet.
- **Sin NAT, ACLs ni paquetes reales:** el simulador opera de forma determinista en memoria; no genera tráfico real, no implementa fragmentación MTU ni reglas de firewall ni nada similar.
- **Sin colas ni latencia en buffers (Módulo 4 omitido):** en el informe preliminar se planteó como extensión opcional una simulación de llegada y salida de paquetes en buffers de tamaño fijo con tiempos de espera y descarte de paquetes. Este módulo quedó fuera de la entrega final para priorizar la estabilidad y pruebas de los módulos centrales; actualmente la latencia es un valor fijo por enlace.
- **Portabilidad de tipos y entorno:** `IPv4` usa `unsigned int` asumiendo 32 bits, y los scripts están probados únicamente en GNU/Linux (`g++`, `bash`, `diff`), no en BSD ni entornos `musl`/BusyBox tal y como se especifica en DEPENDENCIES.md.

### Posibilidades de expansión
La separación en capas facilita ampliar el proyecto sin reescribirlo por completo:
- Cambiar la búsqueda lineal en `src/Routing/table.cpp` por un *radix tree* (trie binario) puede hacerse sin alterar las firmas de `table.hpp` ni tocar `Topology/` o `main.cpp`.
- Migrar `IPv4::value` de `unsigned int` a `uint32_t` (`<cstdint>`) está acotado principalmente a `src/Net/`.
- Añadir un protocolo de enrutamiento dinámico sencillo (por ejemplo, caminos mínimos con Dijkstra *(those who know)* usando la latencia de los enlaces) solo requeriría un nuevo módulo que lea `Topology` y llene las `RoutingTable` existentes.
- Incorporar el módulo pendiente de **colas y buffers** añadiendo una capacidad máxima y una cola por `Interface` en `src/Topology/sim.{hpp,cpp}` para contabilizar tiempos de espera y paquetes descartados.
- Incorporar métricas en `RouteEntry` o soporte para IPv6 (`src/Net/ipv6.{hpp,cpp}`) puede construirse como extensiones directas de las capas actuales.

---

## 7. Uso de LLMs en el proyecto:

- **Herramientas utilizadas:** *Google Antigravity, Google AI Studio, Gemini Web App*
- **Modelos utilizados:** *Gemini 4 Hydrogen, Gemini 4 Neon*
- **En qué se usaron:** Hydrogen se empleó para tareas mundanas o de formato, como normalizar o estilizar el código (como reemplazar espacios por tabulaciones, el formato de este mismo documento, creación de los scripts de bash para el autocompletado y depuración de errores referente al autocompletado). Neon se empleó como *heavy-lifter* en la revisión de código así como consultas de desarrollo, arquitectura (*Hey, I want to implement X, would Y be the best approach?*) y modulación.

---

## Bibliografía

- **Baker, F. (1995).** *RFC 1812: Requirements for IP Version 4 Routers*. Internet Engineering Task Force (IETF). https://datatracker.ietf.org/doc/html/rfc1812
- **cppreference.com.** *C++ Standard Library Reference (`<fstream>`, `<sstream>`, `<stdexcept>`, `<cassert>`, `<climits>`)*. https://en.cppreference.com/
- **Free Software Foundation.** *GNU Bash Reference Manual — Programmable Completion*. https://www.gnu.org/software/bash/manual/
- **Fuller, V., & Li, T. (2006).** *RFC 4632: Classless Inter-domain Routing (CIDR): The Internet Address Assignment and Aggregation Plan*. IETF. https://datatracker.ietf.org/doc/html/rfc4632
- **Postel, J. (1981).** *RFC 791: Internet Protocol*. IETF. https://datatracker.ietf.org/doc/html/rfc791
- **Zsh Development Group.** *The Z Shell Manual — Completion System*. https://zsh.sourceforge.io/Doc/



