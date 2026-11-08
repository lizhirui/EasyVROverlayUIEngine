from demo.demo_scene import demo_scene
from demo.scene import set_up_scene
from easyvr.application import run

def run_demo():
    demo = demo_scene()
    set_up_scene(demo)
    run()

if __name__ == "__main__":
    run_demo()