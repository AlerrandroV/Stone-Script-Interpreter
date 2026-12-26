# Errores

<!-- arte: erros 7 -->

## Errores de sintaxis

Se encuentran antes de que el script se ejecute, con archivo, línea y columna:

```texto
juego.ss:3:8: expected an expression
```

Para solo comprobar, sin ejecutar:

```sh
mindstone --check juego.ss
```

## Errores de ejecución

Paran **el frame actual** en la línea del error. El frame siguiente se ejecuta con
normalidad, así que el juego continúa, pero lo que vendría después de esa línea no
ocurre. El mensaje aparece en la última línea de la pantalla, y la lista completa
sale en la terminal cuando el juego termina.

```stonescript rodar 50x4
var lista = [1, 2]
>`1,1,esta línea aparece
var x = lista[7]
>`1,2,esta no
```

## Mensajes comunes

Los mensajes están en inglés.

| Mensaje | Causa probable |
|---|---|
| `cannot call 'X' on the text "nombre"` | `nombre` no existe y se convirtió en [texto](variaveis.md#palabras-sueltas): revisa la escritura o el `import` |
| `(is 'nombre' defined?)` | el mismo caso |
| `division by zero` | el divisor vale 0 en algún frame |
| índice fuera de la lista | la lista está vacía o el bucle pasó del final |

## Depurar

- Muestra valores en la pantalla con `>@valor@`: las impresiones simples se
  apilan en la esquina.
- Ejecuta unos frames sin abrir la pantalla, con teclas simuladas:

```sh
mindstone --frames 60 --press 10:down --press 30:primary juego.ss
```

- `--seed 1` repite siempre los mismos números al azar.
- Prueba trozos de código en la [consola](console.md).
