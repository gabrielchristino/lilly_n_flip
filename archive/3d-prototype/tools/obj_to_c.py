import os
import glob
import re

def sanitize_name(name):
    # Remove qualquer caractere que não seja letra ou número, trocando por underline
    return re.sub(r'[^a-zA-Z0-9]', '_', name)

def generate_c_header(obj_file):
    base_filename = os.path.basename(obj_file)
    if base_filename.lower().endswith('.obj'):
        base_filename = base_filename[:-4]
        
    safe_model_name = sanitize_name(base_filename)
    output_h = f"{safe_model_name.lower()}.h"
    
    global_verts = []
    groups = {}
    current_group = "corpo"
    groups[current_group] = {'verts': [], 'faces': [], 'vert_map': {}}
    
    current_mat_id = 0
    materials = {}
    
    with open(obj_file, "r", encoding="utf-8") as f:
        for line in f:
            if line.startswith("v "):
                parts = line.split()
                global_verts.append(f"{{{parts[1]}f, {parts[2]}f, {parts[3]}f}}")
            elif line.startswith("g ") or line.startswith("o "):
                g_name = line.split()[1].strip()
                if g_name != "Frog": 
                    current_group = g_name
                    if current_group not in groups:
                        groups[current_group] = {'verts': [], 'faces': [], 'vert_map': {}}
            elif line.startswith("usemtl "):
                mat_name = line.split()[1]
                if mat_name not in materials:
                    materials[mat_name] = len(materials)
                current_mat_id = materials[mat_name]
            elif line.startswith("f "):
                parts = line.split()[1:]
                raw_indices = [p.split('/')[0] for p in parts]
                
                local_indices = []
                for idx_str in raw_indices:
                    global_idx = int(idx_str) - 1
                    if global_idx not in groups[current_group]['vert_map']:
                        local_idx = len(groups[current_group]['verts'])
                        groups[current_group]['vert_map'][global_idx] = local_idx
                        groups[current_group]['verts'].append(global_verts[global_idx])
                    local_indices.append(str(groups[current_group]['vert_map'][global_idx]))
                    
                groups[current_group]['faces'].append((local_indices, current_mat_id))

    groups = {k: v for k, v in groups.items() if len(v['verts']) > 0}
    is_single_group = (len(groups) == 1)

    guard_name = f"{safe_model_name.upper()}_H"
    with open(output_h, "w", encoding="utf-8") as out:
        out.write(f"#ifndef {guard_name}\n#define {guard_name}\n\n")
        out.write(f"// --- {safe_model_name.upper()} (Rigged Parts) ---\n")
        
        for g_name, data in groups.items():
            safe_g_name = sanitize_name(g_name)
            
            if is_single_group:
                prefix = safe_model_name.lower()
                PREFIX = safe_model_name.upper()
            else:
                if safe_g_name.lower().startswith(safe_model_name.lower()):
                    prefix = safe_g_name.lower()
                    PREFIX = safe_g_name.upper()
                else:
                    prefix = f"{safe_model_name.lower()}_{safe_g_name.lower()}"
                    PREFIX = f"{safe_model_name.upper()}_{safe_g_name.upper()}"
            
            out.write(f"const int {PREFIX}_VERTICES_COUNT = {len(data['verts'])};\n")
            out.write(f"const float {prefix}_vertices[{len(data['verts'])}][3] = {{\n    ")
            for i, v in enumerate(data['verts']):
                out.write(v + (", " if i < len(data['verts']) - 1 else ""))
                if (i + 1) % 3 == 0 and i < len(data['verts']) - 1:
                    out.write("\n    ")
            out.write("\n};\n\n")
            
            out.write(f"const int {PREFIX}_FACES_COUNT = {len(data['faces'])};\n")
            out.write(f"const Face3D {prefix}_faces[{len(data['faces'])}] = {{\n    ")
            for i, face_data in enumerate(data['faces']):
                indices, mat_id = face_data
                out.write(f"{{{len(indices)}, {{{', '.join(indices)}}}, {mat_id}}}")
                if i < len(data['faces']) - 1:
                    out.write(",\n    ")
            out.write("\n};\n\n")
            
        out.write(f"#endif // {guard_name}\n")

    print(f"Sucesso! '{output_h}' gerado.")
    return output_h # Retorna o nome do arquivo que acabou de ser criado

def update_master_header(generated_files):
    with open("models.h", "w", encoding="utf-8") as master:
        master.write("#ifndef MODELS_H\n#define MODELS_H\n\n")
        master.write("// --- ARQUIVO MESTRE GERADO AUTOMATICAMENTE ---\n\n")
        master.write("#include \"models_common.h\"\n\n")
        
        # Inclui APENAS os arquivos que o script acabou de processar
        for h_file in sorted(set(generated_files)):
            master.write(f'#include "{h_file}"\n')
            
        master.write("\n#endif // MODELS_H\n")
    print("Arquivo mestre 'models.h' atualizado com sucesso!")

if __name__ == "__main__":
    objs = glob.glob("*.obj")
    if not objs:
        print("Nenhum arquivo .obj encontrado na pasta!")
    else:
        print("Arquivos .obj encontrados na pasta:")
        for idx, obj in enumerate(objs):
            print(f"[{idx}] {obj}")
        
        print(f"\n[T] Converter TODOS os arquivos")
        
        escolha_str = input("\nDigite o número do arquivo .obj (ou 'T' para todos): ").strip().upper()
        
        if escolha_str == 'T':
            print("\nIniciando conversão em lote...")
            arquivos_gerados = []
            for obj in objs:
                arquivos_gerados.append(generate_c_header(obj))
            
            update_master_header(arquivos_gerados)
            print("\n*** Conversão em lote concluída com sucesso! ***")
        else:
            try:
                escolha = int(escolha_str)
                if 0 <= escolha < len(objs):
                    h_gerado = generate_c_header(objs[escolha])
                    update_master_header([h_gerado])
                else:
                    print("Número inválido!")
            except ValueError:
                print("Por favor, digite um número válido ou 'T'.")