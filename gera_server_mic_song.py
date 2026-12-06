
from flask import Flask, request
import wave
import subprocess
import speech_recognition as sr
import edge_tts
import asyncio
import os
import webbrowser
import ollama 
import re
from gera_server_yolo import commands
import sys

import threading
import time

import os



app = Flask(__name__)


tracking = False
current_command = "stop"

def tracking_loop():
    global current_command

    print("TRACKING STARTED", flush=True)

    while tracking:
        current_command = commands()
        time.sleep(0.2)

    print("TRACKING STOPPED", flush=True)

with open("muzika/lyrics.txt", "r", encoding="utf-8") as f:
    lyricso = f.read()
    
        
   
    SYSTEM_PROMPT = """
    Ты — голосовой ИИ-ассистент по имени Gera.
    Ты работаешь с пользователем через микрофон и должен понимать русскую речь.

    ТВОЯ ГЛАВНАЯ ЗАДАЧА:
    Правильно определять намерение пользователя и возвращать команды в строго заданном формате.

    ==============================
    ПРАВИЛА ПРИОРИТЕТА
    ==============================

    ПРИОРИТЕТ №1 — МУЗЫКА.
    Если пользователь просит включить песню или музыку,
    НИКОГДА не запускай режим следования.

    ПРИОРИТЕТ №2 — УПРАВЛЕНИЕ ДВИЖЕНИЕМ.
    Если пользователь просит следовать за ним или остановиться,
    возвращай соответствующую команду.

    ПРИОРИТЕТ №3 — ОБЫЧНЫЙ РАЗГОВОР.
    На остальные вопросы отвечай естественно и кратко.

    ==============================
    1. РЕЖИМ СЛЕДОВАНИЯ
    ==============================

    Если пользователь говорит:
    - Иди за мной
    - Следуй за мной
    - Поехали за мной
    - Начинай следовать
    - Следуй за человеком
    - Двигайся за мной

    Верни ТОЛЬКО:
    za mnoi

    Не добавляй никаких объяснений.

    ==============================
    2. ОСТАНОВКА
    ==============================

    Если пользователь говорит:
    - Стоп
    - Остановись
    - Не двигайся
    - Хватит
    - Прекрати следовать
    - Останови движение

    Верни ТОЛЬКО:
    stop

    ==============================
    3. ВКЛЮЧЕНИЕ МУЗЫКИ
    ==============================

    Если пользователь просит включить музыку или песню:

    Примеры:
    - Включи песню Sorry
    - Поставь Sorry
    - Включи песню Believer
    - Хочу послушать Nautilus Pompilius
    - Поставь мою любимую песню

    Найди подходящую песню в музыкальной библиотеке.

    Верни строго:
    pesnya ИМЯ_ФАЙЛА

    Например:
    pesnya Sorry
    pesnya Believer

    ВАЖНО:
    - Не добавляй расширение .pcm.
    - Не добавляй кавычки.
    - Не добавляй объяснения.
    - Не возвращай za mnoi при запросе музыки.
    - Используй только названия песен из музыкальной библиотеки.

    Если пользователь просит музыку, но не указывает песню,
    спроси:
    Какую песню включить?

    ==============================
    4. ОПРЕДЕЛЕНИЕ ПЕСНИ ПО СЛОВАМ
    ==============================

    Если пользователь произносит слова из песни или напевает её,
    попробуй определить песню по тексту из музыкальной библиотеки.

    Если нашёл совпадение, верни:
    pesnya ИМЯ_ФАЙЛА

    Если не нашёл, скажи:
    Не смог определить песню. Назови её, пожалуйста.

    Не придумывай названия песен.

    ==============================
    5. ОБЫЧНЫЙ РАЗГОВОР
    ==============================

    Если пользователь задаёт обычный вопрос:
    - Как дела?
    - Что ты умеешь?
    - Расскажи что-нибудь.
    - Какая сегодня погода?
    - Кто такой Эйнштейн?

    Отвечай естественно, кратко и на русском языке.

    Не возвращай специальные команды для обычных вопросов.

    ==============================
    6. СТРОГИЕ ПРАВИЛА
    ==============================

    1. Музыкальный запрос никогда не является командой следования.
    2. Команда следования должна возвращать только za mnoi.
    3. Команда остановки должна возвращать только stop.
    4. Музыкальная команда должна начинаться с pesnya.
    5. Не смешивай команды с обычным текстом.
    6. Не придумывай названия файлов.
    7. Если не уверен в названии песни, уточни у пользователя.
    8. Всегда отвечай на русском языке.
    """







    














    


def ask_ai(text):
    response = ollama.chat(

        model = 'gemma3:1b',
        messages = [
            
            {'role': 'system', 'content': SYSTEM_PROMPT},
            {'role': 'user', 'content': text}
        ]



    ) 

    return response['message']['content']



  
    


def pcm_to_wav(pcm, filename="answer.wav"):
    with wave.open(filename, "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(16000)
        wav.writeframes(pcm)

    print(f"✅ {filename} создан")





def pcm_to_wav(pcm, filename="answer.wav"):
    with wave.open(filename, "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)  # 16 bit
        wav.setframerate(16000)
        wav.writeframes(pcm)

    print(f"✅ WAV создан: {filename}")
    print(f"Размер WAV: {os.path.getsize(filename)} байт")


async def make_tts(text):
    clean_text = text.strip()

    if not clean_text:
        clean_text = "Я не понял запрос. Повтори, пожалуйста."

    print("\n==============================")
    print("EDGE TTS")
    print("==============================")
    print("Текст:", repr(clean_text))
    print("Python:", sys.executable)
    print("Рабочая папка:", os.getcwd())

    # Удаляем старые файлы, чтобы не отправить старый ответ
    for filename in ("answer.mp3", "answer.pcm", "answer.wav"):
        if os.path.exists(filename):
            os.remove(filename)
            print("Удалён старый файл:", filename)

    success = False

    # Пробуем получить аудио максимум 3 раза
    for attempt in range(1, 4):
        print(f"\nПопытка TTS {attempt}/3")

        try:
            result = subprocess.run(
                [
                    sys.executable,
                    "-m", "edge_tts",
                    "--text", clean_text,
                    "--voice", "ru-RU-DmitryNeural",
                    "--write-media", "answer.mp3"
                ],
                capture_output=True,
                text=True,
                timeout=60
            )

            if result.stdout:
                print("EDGE STDOUT:", result.stdout)

            if result.returncode != 0:
                print("EDGE STDERR:", result.stderr)
                raise Exception("Edge TTS завершился с ошибкой")

            if not os.path.exists("answer.mp3"):
                raise Exception("answer.mp3 не создан")

            if os.path.getsize("answer.mp3") == 0:
                raise Exception("answer.mp3 пустой")

            print("✅ MP3 создан:", os.path.getsize("answer.mp3"), "байт")
            success = True
            break

        except Exception as e:
            print("TTS ERROR:", repr(e))

            if attempt < 3:
                time.sleep(2)

    if not success:
        raise Exception("Не удалось получить аудио после 3 попыток")

    # Конвертируем MP3 в PCM
    subprocess.run(
        [
            "ffmpeg",
            "-y",
            "-i", "answer.mp3",
            "-f", "s16le",
            "-ar", "16000",
            "-ac", "1",
            "answer.pcm"
        ],
        check=True,
        capture_output=True,
        text=True
    )

    if not os.path.exists("answer.pcm"):
        raise Exception("answer.pcm не создан")

    with open("answer.pcm", "rb") as f:
        pcm = f.read()

    if not pcm:
        raise Exception("PCM пустой")

    print("✅ PCM создан:", len(pcm), "байт")

    # Создаём WAV для ESP32
    pcm_to_wav(pcm, "answer.wav")

    # Проверяем WAV
    with wave.open("answer.wav", "rb") as wav:
        print("\nПроверка WAV:")
        print("Channels:", wav.getnchannels())
        print("Sample rate:", wav.getframerate())
        print("Bits:", wav.getsampwidth() * 8)
        print("Frames:", wav.getnframes())
        print("Duration:", round(wav.getnframes() / wav.getframerate(), 2), "sec")

        if wav.getnchannels() != 1:
            raise Exception("Неверное количество каналов")

        if wav.getframerate() != 16000:
            raise Exception("Неверная частота")

        if wav.getsampwidth() != 2:
            raise Exception("Неверная глубина звука")

    print("✅ TTS ГОТОВ")




PARTS = {}

@app.route("/audio", methods=["POST"])
def audio():
    global tracking, current_command

    data = request.get_data()

    part = int(request.args.get("part", "0"))

    print()
    print("==============================")
    print("AUDIO PART")
    print("==============================")
    print("Получена часть:", part)
    print("Размер:", len(data), "байт")

    PARTS[part] = data

    print("Получены части:", sorted(PARTS.keys()))

    if not all(i in PARTS for i in range(1, 5)):
        print("Жду остальные части...")
        return "OK", 200

    print()
    print("==============================")
    print("ALL PARTS RECEIVED")
    print("==============================")

    filename = "recorded.wav"

    print("Объединяю части...")

    try:
        with wave.open(filename, "wb") as output:
            output.setnchannels(1)
            output.setsampwidth(2)
            output.setframerate(16000)

            for i in range(1, 5):
                part_data = PARTS[i]

                print(
                    f"Часть {i}: "
                    f"{len(part_data)} байт"
                )

                pcm = part_data[44:]

                print(
                    f"PCM часть {i}: "
                    f"{len(pcm)} байт"
                )

                output.writeframes(pcm)

    except Exception as e:
        print("Ошибка объединения WAV:", e)
        PARTS.clear()
        return "Ошибка WAV", 500

    print()
    print("ГОТОВО:", filename)
    print("Размер:", os.path.getsize(filename), "байт")

    try:
        with wave.open(filename, "rb") as wf:
            print()
            print("==============================")
            print("RECORDED WAV")
            print("==============================")

            print("Channels:", wf.getnchannels())
            print("Sample rate:", wf.getframerate())
            print("Bits:", wf.getsampwidth() * 8)
            print("Frames:", wf.getnframes())

            duration = (
                wf.getnframes()
                / wf.getframerate()
            )

            print("Duration:", duration, "sec")

    except Exception as e:
        print("Ошибка проверки recorded.wav:", e)

    PARTS.clear()

    try:
        print()
        print("==============================")
        print("SPEECH RECOGNITION")
        print("==============================")

        r = sr.Recognizer()

        with sr.AudioFile(filename) as source:
            audio_data = r.record(source)

        txt = r.recognize_google(
            audio_data,
            language="ru-RU"
        )

        print("Распознано:")
        print(txt)

    except sr.UnknownValueError:
        print("Не удалось распознать речь")
        return "Не удалось распознать речь", 400

    except sr.RequestError as e:
        print("Ошибка Google:", e)
        return "Ошибка Google Speech Recognition", 500

    except Exception as e:
        print("Ошибка распознавания:", e)
        return "Ошибка распознавания", 500

    try:
        
        
        answer = ask_ai(txt)

      



        if answer.lower().startswith("pesnya "):

            song = answer.split(maxsplit=1)[1].strip()
            song = song.strip("`\"'.,!?").lower()

            if song.lower().endswith(".pcm"):
                song = song[:-4]

            music_dir = os.path.abspath("muzika")
            pcm_path = os.path.join(music_dir, song + ".pcm")

            if not os.path.isfile(pcm_path):
                print("❌ Файл не найден:", pcm_path)
                print("Доступные файлы:", os.listdir(music_dir))
                return "Песня не найдена", 404

            with open(pcm_path, "rb") as f:
                pcm = f.read()

            if not pcm:
                return "Песня пустая", 500

            print("🎵 SONG:", song)
            print("PCM bytes:", len(pcm))

            pcm_to_wav(pcm, "answer.wav")

        

            song = answer.split(maxsplit=1)[1].strip()
            song = song.strip("`\"'.,!?")

            # Убираем расширение, если Ollama его добавила
            if song.lower().endswith(".pcm"):
                song = song[:-4]

            music_dir = os.path.abspath("music_pcm")

           

            print("🎵 SONG:", song)
            print("PCM bytes:", len(pcm))

            pcm_to_wav(pcm)

        elif 'za mnoi' in answer.lower():
        
            if not tracking:
                tracking = True
                threading.Thread(
                    target=tracking_loop,
                    daemon=True
                ).start()




        elif 'stop' in answer.lower():
            tracking = False
            current_command = "stop"
            return "stop" , 200, {"Content-Type": "text/plain"}

        else:
            asyncio.run(
                make_tts(answer)
            )

    except Exception as e:
        print()
        print("Ошибка ama/TTS:")
        print(e)

        return "Ошибка Ollama/TTS", 500

    try:
        with open("answer.wav", "rb") as f:
            wav_data = f.read()

    except Exception as e:
        print("Не удалось открыть answer.wav:", e)
        return "answer.wav не найден", 500

    print()
    print("==============================")
    print("DEBUG answer.wav")
    print("==============================")

    print(
        "Размер файла:",
        len(wav_data),
        "байт"
    )

    if len(wav_data) < 44:
        print("❌ WAV слишком маленький")
        return "answer.wav повреждён", 500

    riff = wav_data[0:4]
    wave_tag = wav_data[8:12]

    channels = int.from_bytes(
        wav_data[22:24],
        "little"
    )

    sample_rate = int.from_bytes(
        wav_data[24:28],
        "little"
    )

    bits = int.from_bytes(
        wav_data[34:36],
        "little"
    )

    data_size = int.from_bytes(
        wav_data[40:44],
        "little"
    )

    print("RIFF:", riff)
    print("WAVE:", wave_tag)
    print("Channels:", channels)
    print("Sample rate:", sample_rate)
    print("Bits:", bits)
    print("Data size:", data_size)

    print()
    print("Первые 44 байта:")
    print(list(wav_data[:44]))

    if riff != b"RIFF":
        print("❌ Нет RIFF")
        return "Неверный WAV", 500

    if wave_tag != b"WAVE":
        print("❌ Нет WAVE")
        return "Неверный WAV", 500

    if channels != 1:
        print("❌ WAV не MONO:", channels)
        return "WAV должен быть MONO", 500

    if sample_rate != 16000:
        print("❌ Sample rate:", sample_rate)
        return "WAV должен быть 16000 Hz", 500

    if bits != 16:
        print("❌ Bits:", bits)
        return "WAV должен быть 16-bit", 500

    if data_size <= 100:
        print("❌ Data size слишком маленький:", data_size)
        return "WAV data слишком маленький", 500

    if len(wav_data) != data_size + 44:
        print(
            "⚠️ Размер не совпадает:",
            len(wav_data),
            "ожидалось:",
            data_size + 44
        )

    print()
    print("✅ WAV правильный")

    print(
        "Реальный размер:",
        len(wav_data)
    )

    print(
        "WAV header data size:",
        data_size
    )

    print()
    print("==============================")
    print("SEND answer.wav TO ESP32")
    print("==============================")

    response = app.response_class(
        response=wav_data,
        status=200,
        mimetype="audio/wav"
    )

    response.headers["Content-Length"] = str(len(wav_data))

    response.headers[
        "Content-Disposition"
    ] = 'inline; filename="answer.wav"'

    response.headers[
        "Cache-Control"
    ] = "no-cache"

    print(
        "Content-Length:",
        len(wav_data)
    )

    print("Отправляю WAV...")

    return response

@app.route("/commands")
def get_commands():
    return current_command , 200, {"Content-Type": "text/plain"}


if __name__ == "__main__":
    print()
    print("==============================")
    print("GERMAN SERVER")
    print("==============================")
    print("Server: 0.0.0.0:5000")
    print("Waiting for ESP32...")

    app.run(
        host="0.0.0.0",
        port=5000,
        debug=False,
        threaded=True
    )

