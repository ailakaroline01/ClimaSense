import pandas as pd
import tensorflow as tf
from sklearn.model_selection import train_test_split
from sklearn.preprocessing import StandardScaler
import joblib
import numpy as np

df = pd.read_csv('dataset_temp.csv')

df['data_hora'] = pd.to_datetime(df['data_hora'])

df['hora_numerica'] = (
    df['data_hora'].dt.hour +
    df['data_hora'].dt.minute / 60.0
)

X = df[
    [
        'dia_semana',
        'hora_numerica',
        'temp_interna',
        'umidade_interna',
        'delta_temp'
    ]
].values

y = df['temp_futura'].values

#split teste/treino 70/30
X_train, X_test, y_train, y_test = train_test_split(
    X,
    y,
    test_size=0.30,
    random_state=42
)

#normalização
scaler = StandardScaler()

X_train_scaled = scaler.fit_transform(X_train)
X_test_scaled = scaler.transform(X_test)

#rede neuraql
model = tf.keras.Sequential([
    tf.keras.layers.Input(shape=(5,)),

    tf.keras.layers.Dense(
        16,
        activation='relu'
    ),

    tf.keras.layers.Dense(
        8,
        activation='relu'
    ),

    tf.keras.layers.Dense(
        1
    )
])

#compilar
model.compile(
    optimizer='adam',
    loss='mse',
    metrics=['mae']
)

#earlyStopping
early_stop = tf.keras.callbacks.EarlyStopping(
    monitor='val_loss',
    patience=10,
    restore_best_weights=True
)

#treinar
history = model.fit(
    X_train_scaled,
    y_train,
    epochs=100,
    validation_split=0.10,
    callbacks=[early_stop],
    verbose=1
)

#avaliação
loss, mae = model.evaluate(
    X_test_scaled,
    y_test,
    verbose=0
)

y_pred = model.predict(
    X_test_scaled
).flatten()

erro = np.abs(y_test - y_pred)

acc05 = (erro <= 0.5).mean() * 100
acc10 = (erro <= 1.0).mean() * 100

print("RESULTADOS")

print(f"Loss (MSE): {loss:.4f}")
print(f"MAE: {mae:.3f} °C")
print(f"Acurácia ±0.5°C: {acc05:.2f}%")
print(f"Acurácia ±1.0°C: {acc10:.2f}%")

model.save("modelo.keras")

print("\nModelo salvo:")
print("modelo.keras")

joblib.dump(
    scaler,
    "scaler.pkl"
)

print("Scaler salvo:")
print("scaler.pkl")


print("\nconst float media[] = {")
print(", ".join(f"{x:.6f}" for x in scaler.mean_))
print("};")

print("\nconst float desvio[] = {")
print(", ".join(f"{x:.6f}" for x in scaler.scale_))
print("};")

for i in range(5):
    print(
        f"Real: {y_test[i]:.2f}°C | "
        f"Previsto: {y_pred[i]:.2f}°C"
    )