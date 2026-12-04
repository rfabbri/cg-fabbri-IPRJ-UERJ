# Hello Triangle em Vulkan — Prompts e Registro da Atividade

**Aluno:** Eduardo Freitas (`eduardofreitas12`)  
**Arquivo implementado:** [hello-triangle.cpp](hello-triangle.cpp)

---

## Prompts utilizados na sessão (04/12/2026)

1. **08:39 (-03:00)** — Definição dos objetivos da atividade:
   > bom dia.  
   > O professor passou novas tarefas.  
   > 1- atualizar o repositório -> aula passada: SPECS.md e hello-specs.cpp e logar no antigravity (agy)  
   > 2- Objetivo hello-triangle.cpp  
   > 2.1- Resultado: Renderizar um triangulo na tela c/vulkan  
   > 2.2- Resultado: também renderizar a letra E ao lado e atrás do triangulo  
   > 2.3- tornar o triangulo transparente para aparecer a letra toda

2. **08:50 (-03:00)** — Ajuste do estilo da letra E para wireframe sem preenchimento:
   > renderiza o triangulo com a letra E atras dele no estilo wireframe sem área/sem preenchimento. O triangulo deve ser transpárente

3. **08:55 (-03:00)** — Execução do binário compilado:
   > ./build/hello-triangle

4. **09:16 (-03:00)** — Versão com o triângulo transparente:
   > faz agora um com o triangulo transparente

5. **09:27 (-03:00)** — Versão com o triângulo quase opaco (95%):
   > faz um agora que o triangulo seja quase opaco, 95%

6. **09:33 (-03:00)** — Execução simultânea das instâncias (95% opaco e 100% opaco):
   > só que ele quer os 2 rodando simultaneamente, então roda pra mim esse e o que o triangulo é 100% opaco

7. **09:37 (-03:00)** — Registro dos prompts, commit e Pull Request:
   > o professor quer que você salve nossos prompts em  hello_triangle.md commitemos nossas mudanças e se possivel faça um pull request

---

## Resumo da solução implementada

- **Janela e Superfície:** X11/Xlib (`VK_KHR_xlib_surface`) integrada à API Vulkan C++ (`vulkan.hpp`).
- **Letra "E" em wireframe sem preenchimento:** construída com os 12 segmentos do seu contorno (`vk::PrimitiveTopology::eLineList`, 24 vértices, `z = 0.7`, cor amarelo-ouro opaca) e `wideLines` habilitado quando suportado pela GPU.
- **Triângulo com opacidade configurável:** desenhado à frente (`z = 0.2`) com *depth testing* (`depthWriteEnable = false`) e *alpha blending* (`eSrcAlpha` / `eOneMinusSrcAlpha`), controlado via *push constant* no fragment shader.
- **Compilação:**
  ```bash
  g++ -std=c++17 -Wall -Wextra -pedantic \
    -isystem /home/aluno/Downloads/vulkansdk-linux-x86_64-1.4.363.1/1.4.363.1/x86_64/include \
    eduardo-freitas/hello-triangle.cpp \
    -L/home/aluno/Downloads/vulkansdk-linux-x86_64-1.4.363.1/1.4.363.1/x86_64/lib/VulkanLoader/lib \
    -lvulkan -lX11 -o build/hello-triangle
  ```
- **Execução:**
  ```bash
  ./build/hello-triangle              # padrão: 95% opaco
  ./build/hello-triangle --alpha 1.0  # 100% opaco
  ./build/hello-triangle --alpha 0.25 # 25% opaco (transparente)
  ```
  *(Na janela aberta: teclas `1`/`t` = 25%, `2`/`m` = 55%, `3`/`o` = 95%, `↑`/`↓` ajustam de 5% em 5%, e `ESC`/`q` encerram.)*
