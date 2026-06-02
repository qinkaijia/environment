import sqlite3
from datetime import datetime

DB_PATH = 'sensor.db'


def init_db():
    conn = sqlite3.connect(DB_PATH)
    c = conn.cursor()
    c.execute('''
        CREATE TABLE IF NOT EXISTS sensors (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            temp REAL,
            hum REAL,
            dist INTEGER,
            motion INTEGER,
            fan INTEGER,
            alarm INTEGER,
            timestamp TEXT
        )
    ''')
    conn.commit()
    conn.close()


def save_data(data):
    conn = sqlite3.connect(DB_PATH)
    c = conn.cursor()
    c.execute('''
        INSERT INTO sensors (temp, hum, dist, motion, fan, alarm, timestamp)
        VALUES (?, ?, ?, ?, ?, ?, ?)
    ''', (
        data.get('t', 0),
        data.get('h', 0),
        data.get('d', -1),
        data.get('m', 0),
        data.get('f', 0),
        data.get('a', 0),
        datetime.now().isoformat()
    ))
    conn.commit()
    conn.close()


def get_latest():
    conn = sqlite3.connect(DB_PATH)
    c = conn.cursor()
    c.execute('SELECT * FROM sensors ORDER BY id DESC LIMIT 1')
    row = c.fetchone()
    conn.close()
    if row:
        return {
            'id': row[0],
            't': row[1], 'h': row[2], 'd': row[3],
            'm': row[4], 'f': row[5], 'a': row[6],
            'timestamp': row[7]
        }
    return {}


def get_history(limit=100):
    conn = sqlite3.connect(DB_PATH)
    c = conn.cursor()
    c.execute('SELECT * FROM sensors ORDER BY id DESC LIMIT ?', (limit,))
    rows = c.fetchall()
    conn.close()
    result = []
    for r in reversed(rows):
        result.append({
            'id': r[0],
            't': r[1], 'h': r[2], 'd': r[3],
            'm': r[4], 'f': r[5], 'a': r[6],
            'timestamp': r[7]
        })
    return result


def trim_history(max_count=200):
    conn = sqlite3.connect(DB_PATH)
    c = conn.cursor()
    c.execute('SELECT COUNT(*) FROM sensors')
    count = c.fetchone()[0]
    if count > max_count:
        c.execute('DELETE FROM sensors WHERE id <= (SELECT id FROM sensors ORDER BY id DESC LIMIT 1 OFFSET ?)', (max_count,))
        conn.commit()
    conn.close()
