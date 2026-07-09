#tflite -> model.h

with open("modelo.tflite", "rb") as f:
    data = f.read()

with open("model.h", "w") as f:

    f.write("#ifndef MODEL_H\n")
    f.write("#define MODEL_H\n\n")

    f.write("const unsigned char model[] = {\n")

    for i, byte in enumerate(data):

        f.write(str(byte))

        if i != len(data) - 1:
            f.write(",")

        if i % 20 == 0:
            f.write("\n")

    f.write("\n};\n\n")

    f.write(f"const unsigned int model_len = {len(data)};\n\n")
    f.write("#endif")

print("model.h criado com sucesso!")