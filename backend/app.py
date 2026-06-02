from flask import Flask, request, jsonify, render_template
from flask_socketio import SocketIO
from flask_cors import CORS
import database as db
import time

app = Flask(__name__)
app.config['SECRET_KEY'] = 'secret!'
socketio = SocketIO(app, cors_allowed_origins="*", async_mode='eventlet')
CORS(app)

# 初始化数据库
db.init_db()

# 阈值缓存
thresholds = {'t': 35.0, 'h': 80.0, 'd': 10, 'fm': 0, 'fs': 0}

# 数据库记录控制
last_db_save_time = 0
DB_SAVE_INTERVAL = 120  # 每 2 分钟记录一次
DB_MAX_RECORDS = 200


@app.route('/')
def index():
    return render_template('index.html')


@app.route('/api/data', methods=['POST'])
def receive_data():
    global last_db_save_time
    data = request.get_json()
    if not data:
        return jsonify({"status": "error", "msg": "no data"}), 400

    # 实时推送始终进行
    socketio.emit('sensor_update', data)

    # 每 2 分钟存一次数据库
    now = time.time()
    if now - last_db_save_time >= DB_SAVE_INTERVAL:
        db.save_data(data)
        db.trim_history(DB_MAX_RECORDS)
        last_db_save_time = now

    return jsonify({"status": "ok"})


@app.route('/api/latest')
def latest():
    return jsonify(db.get_latest())


@app.route('/api/history')
def history():
    limit = request.args.get('limit', 100, type=int)
    return jsonify(db.get_history(limit))


@app.route('/api/threshold', methods=['GET', 'POST'])
def threshold():
    global thresholds
    if request.method == 'POST':
        data = request.get_json()
        if data:
            for k in ['t', 'h', 'd', 'fm', 'fs']:
                if k in data:
                    thresholds[k] = data[k]
        return jsonify({"status": "ok", "thresholds": thresholds})
    return jsonify(thresholds)


if __name__ == '__main__':
    socketio.run(app, host='0.0.0.0', port=5000, debug=True)
