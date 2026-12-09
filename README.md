# Practica 4: Algoritmos Voraces y Codificación Huffman

**Institución:** Instituto Politécnico Nacional — ESCOM  
**Materia:** Análisis y Diseño de Algoritmos  
**Alumno:** Angeles Salinas Daniel Alejandro  
**Boleta:** 2025631016  

## Descripción
Compresor y descompresor de archivos basado en **Codificación Huffman** implementado en C++17. Incluye:
- Empaquetado y lectura real a nivel de bits (`BitWriter` y `BitReader` con desplazamientos y máscaras sobre `uint8_t`).
- Serialización del árbol en preorden (1 bit por nodo + 8 bits por hoja).
- Cabecera de 64 bits (`uint64_t`) con el tamaño original para evitar el *Padding Trap* en el último byte.
- Manejo seguro del caso borde de un solo símbolo único (corrigiendo la desreferencia nula del código base).

## Compilación
```bash
g++ -O2 -std=c++17 huffman.cpp -o huffman