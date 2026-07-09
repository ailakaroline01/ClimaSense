import pandas as pd
import numpy as np
from datetime import datetime, timedelta, time

dias_simulacao = 60
intervalo_minutos = 5  #previsão para 5 min à frente

lista_dados = []

data_base = datetime(2026, 6, 1)

for d in range(dias_simulacao):
    dia = data_base + timedelta(days=d)

    for h in range(8, 22):
        for m in range(0, 60, intervalo_minutos):

            ts = datetime.combine(dia, time(h, m))

            lista_dados.append({
                'data_hora': ts,
                'dia_semana': ts.weekday()
            })

df = pd.DataFrame(lista_dados)

#TEMPERATURA
hora_decimal = (
    df['data_hora'].dt.hour +
    df['data_hora'].dt.minute / 60
)

#Curva térmica diária
df['temp_interna'] = (
    28.5 +
    5.5 * np.sin((hora_decimal - 12) * (np.pi / 12))
)

#Ruído natural
df['temp_interna'] += np.random.normal(
    loc=0,
    scale=0.3,
    size=len(df)
)

#Limites físicos
df['temp_interna'] = df['temp_interna'].clip(23, 34)

#UMIDADE
df['umidade_interna'] = (
    85 -
    (df['temp_interna'] - 20) * 2.5 +
    np.random.normal(0, 1, len(df))
)

df['umidade_interna'] = df['umidade_interna'].clip(40, 95)

#DELTA DA TEMPERATURA
df['delta_temp'] = (
    df['temp_interna']
    .diff()
    .fillna(0)
)

#TEMPERATURA FUTURA (+5 min)
df['temp_futura'] = df['temp_interna'].shift(-1)
df = df.dropna()

df.to_csv('dataset_temp.csv', index=False)

print("Dataset criado com sucesso!")
print(df.head())

print("\nColunas:")
print(df.columns.tolist())