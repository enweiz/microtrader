import numpy as np
import pandas as pd
import dash
from dash import Dash, dcc, html, Input, Output, State, callback
import plotly.graph_objects as go
import base64
import io
from scipy.optimize import minimize

# SVI模型函数
def svi_curve(x, a, b, rho, m, sigma):
    """计算SVI波动率曲线"""
    return a + b * (rho * (x - m) + np.sqrt((x - m)**2 + sigma**2))

# 参数预设方案
preset_params = {
    '典型微笑': {'a': 0.04, 'b': 0.4, 'rho': 0.0, 'm': 0.0, 'sigma': 0.1},
    '左偏微笑': {'a': 0.04, 'b': 0.4, 'rho': -0.7, 'm': 0.1, 'sigma': 0.1},
    '右偏微笑': {'a': 0.04, 'b': 0.4, 'rho': 0.7, 'm': -0.1, 'sigma': 0.1},
    '陡峭微笑': {'a': 0.04, 'b': 0.8, 'rho': 0.0, 'm': 0.0, 'sigma': 0.05},
    '平缓微笑': {'a': 0.04, 'b': 0.2, 'rho': 0.0, 'm': 0.0, 'sigma': 0.2}
}

# 初始参数
params = preset_params['典型微笑'].copy()
T = 1.0  # 期权期限

# 参数范围定义
param_ranges = {
    'a': {'min': 0.0, 'max': 0.1, 'step': 0.01},
    'b': {'min': 0.1, 'max': 1.0, 'step': 0.05},
    'rho': {'min': -0.9, 'max': 0.9, 'step': 0.1},
    'm': {'min': -1.0, 'max': 1.0, 'step': 0.1},
    'sigma': {'min': 0.05, 'max': 0.5, 'step': 0.05}
}

# 生成随机数据函数
def generate_random_data():
    moneyness = np.sort(np.random.uniform(-2, 2, 50))
    vega = np.random.uniform(0.1, 1.0, 50)
    implied_vol = np.sqrt(svi_curve(moneyness, **params)/T) + np.random.normal(0, 0.02, 50)
    return pd.DataFrame({
        'moneyness': moneyness,
        'implied_vol': implied_vol,
        'vega': vega
    })

# SVI拟合函数
def fit_svi(df):
    def objective(p):
        a, b, rho, m, sigma = p
        if not (-1 <= rho <= 1) or b < 0 or sigma <= 0:
            return 1e10
            
        total_var_model = svi_curve(df['moneyness'].values, a, b, rho, m, sigma)
        total_var_market = df['implied_vol'].values ** 2 * T
        weights = df['vega'].values if 'vega' in df else np.ones_like(df['moneyness'].values)
        return np.sum(weights * (total_var_model - total_var_market) ** 2) / np.sum(weights)
    
    result = minimize(objective, [0.04, 0.4, 0.0, 0.0, 0.1],
                     bounds=[(0, 0.1), (0.1, 1.0), (-0.9, 0.9), (-1.0, 1.0), (0.05, 0.5)],
                     method='L-BFGS-B')
    
    return {
        'a': result.x[0],
        'b': result.x[1],
        'rho': result.x[2],
        'm': result.x[3],
        'sigma': result.x[4]
    }, objective(result.x)

# 创建Dash应用
app = Dash(__name__, title="SVI波动率曲线研究")

# 应用布局
app.layout = html.Div([
    html.Div([
        html.H3("SVI波动率曲线研究"),
        dcc.Tabs([
            dcc.Tab(label='曲线分析', children=[
                dcc.Graph(id='total-variance-plot'),
                dcc.Graph(id='implied-vol-plot')
            ]),
            dcc.Tab(label='参数控制', children=[
                html.Div([
                    dcc.Dropdown(
                        id='preset-selector',
                        options=[{'label': k, 'value': k} for k in preset_params.keys()],
                        value='典型微笑'
                    ),
                    *[html.Div([
                        html.Label(f"{param} ({param_ranges[param]['min']} to {param_ranges[param]['max']})"),
                        dcc.Slider(
                            id=f'input-{param}',
                            min=param_ranges[param]['min'],
                            max=param_ranges[param]['max'],
                            step=param_ranges[param]['step'],
                            value=params[param],
                            marks=None,
                            tooltip={"placement": "bottom", "always_visible": True}
                        )
                    ]) for param in params.keys()]
                ])
            ])
        ]),
        html.Button('刷新数据', id='refresh-button'),
        dcc.Store(id='random-data-store'),
        dcc.Download(id='download-data')
    ])
])

# 回调函数
@callback(
    Output('random-data-store', 'data'),
    Input('refresh-button', 'n_clicks'),
    prevent_initial_call=True
)
def refresh_data(n_clicks):
    return generate_random_data().to_dict('records')

@callback(
    [Output(f'input-{param}', 'value') for param in params.keys()],
    Input('preset-selector', 'value')
)
def update_preset(preset):
    return [preset_params[preset][p] for p in params.keys()]

@callback(
    [Output('total-variance-plot', 'figure'),
     Output('implied-vol-plot', 'figure')],
    [Input(f'input-{param}', 'value') for param in params.keys()],
    Input('random-data-store', 'data')
)
def update_plots(a, b, rho, m, sigma, data):
    df = pd.DataFrame(data)
    x = np.linspace(-2, 2, 100)
    y = svi_curve(x, a=a, b=b, rho=rho, m=m, sigma=sigma)
    
    fig1 = go.Figure()
    fig1.add_trace(go.Scatter(x=x, y=y, name='SVI曲线'))
    fig1.add_trace(go.Scatter(
        x=df['moneyness'], 
        y=df['implied_vol']**2*T, 
        mode='markers', 
        name='市场数据',
        marker=dict(size=df['vega']*10)
    ))
    
    fig2 = go.Figure()
    fig2.add_trace(go.Scatter(x=x, y=np.sqrt(y/T), name='隐含波动率'))
    fig2.add_trace(go.Scatter(
        x=df['moneyness'],
        y=df['implied_vol'],
        mode='markers',
        name='市场数据',
        marker=dict(size=df['vega']*10)
    ))
    
    return fig1, fig2

# 运行应用
if __name__ == '__main__':
    app.run(debug=True)