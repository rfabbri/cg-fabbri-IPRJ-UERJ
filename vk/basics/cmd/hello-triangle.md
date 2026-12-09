# Prompts usados para gerar o código do `hello-triangle`

## Contexto / Regra do Projeto (`vk/AGENTS.md`)

> All projects will be using vulkan 1.4 or later

---

## Prompt 1 — Criação inicial do `hello-triangle.cpp`

> Agora crie um hello-triangle.cpp que renderize um triangulo na tela com vulkan, também renderize a letra C ao lado e atrás do triangulo. TOrne o triangulo transparente para aparecer a l etra toda. LEtra no estilo wireteme sem área/sem  preenchimento

## Prompt 2 — Versão opaca (`hello-triangle.cpp`) e segunda versão semitransparente (`hello-triangle-transparent.cpp`)

> altere esse primeiro hello-triangle para deixar o triangulo sem transparencia com a letra atras do triangulo. depois faça um segundo que o triangulo seja transparente e opaco e a letra continue atras, mas aparecendo

## Prompt 3 — Ajuste do `hello-triangle.cpp` para `alpha = 0.95`

> PEnsando que a versão opaco seja 100% e a semitransparente seja 50%. DEixe agora o hello-triangle noral com 95% de transparência

**Esclarecimento confirmado:**
> `alpha = 0.95` (na escala definida: opaco = 100%, semitransparente = 50% — triângulo quase totalmente opaco, deixando a letra C aparecer bem de leve atrás).
