import pandas as pd

df = pd.read_csv("app/ml/data/dataset_with_metadata.csv")
artists_titles = df[["label", "artist", "title"]]

# Сохранить в отдельный CSV
artists_titles.to_csv("app/ml/data/artists_titles.csv", index=False)

