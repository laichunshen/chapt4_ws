import rclpy
from rclpy.node import Node
from chapt4_interfaces.srv import FaceDetector
import face_recognition
import cv2
from ament_index_python.packages import get_package_share_directory #获取功能包share目录绝对路径
import os
from cv_bridge import CvBridge
import time
from rcl_interfaces.srv import SetParameters
from rcl_interfaces.msg import Parameter, ParameterValue ,ParameterType

class FaceDetectClientNode(Node):
    def __init__(self):
        super().__init__('face_detect_client_node')
        self.bridge =  CvBridge()
        self.default_image_path = os.path.join(
            get_package_share_directory('demo_python_service') , 'resource/test.jpg')
        self.get_logger().info(f"人脸检测客户端已启动！")
        self.client = self.create_client(FaceDetector,'face_detect')
        self.image = cv2.imread(self.default_image_path)

    def call_set_parameters(self,parameters):
        #创建客户端，等待服务端上线
        update_param_client = self.create_client(SetParameters,'/face_detect_node/set_parameters')
        while self.update_param_client.wait_for_service(timeout_sec= 1.0) is False:
            self.get_logger().info('等待服务端上线！')
        #创建request
        request = SetParameters.Request()
        request.parameters = parameters
        #调用服务端更新参数
        future = update_param_client.call_async(request)
        rclpy.spin_until_future_complete(self,future)
        response = future.result()
        return response
    
    def update_detect_model(self,model='hog'):
        #根据传入的model,构造parameters,调用call_set_parameters
        #创建参数对象
        param = Parameter()
        param.name = 'model'
        #创建参数值对象
        param_value = ParameterValue()
        param_value.string_value = model
        param_value.type = ParameterType.PARAMETER_STRING
        param.value = param_value
        #请求参数更新
        response = self.call_set_parameters([param])
        for result in response.results:
            self.get_logger().info(f"设置参数结果:{result.successful} {result.reason}")

    def send_request(self):
        #1.判断服务端是否在线
        while self.client.wait_for_service(timeout_sec= 1.0) is False:
            self.get_logger().info('等待服务端上线！')
        #2.构造request
        request = FaceDetector.Request()
        request.image = self.bridge.cv2_to_imgmsg(self.image)
        #3.发送请求并等待处理完成
        future = self.client.call_async(request)#并没有包含响应结果，需要等待服务端处理完成才会把结果放到future中
        # while not future.done():
        #     time.sleep(1.0)

        #rclpy.spin_until_future_complete(self,future)
        def result_callback(result_future):
            response = result_future.result()
            self.get_logger().info(f'接收到响应，共有{response.number}张人脸，耗时{response.use_time}s')
            #self.show_response(response)
        future.add_done_callback(result_callback)
        

    def show_response(self,response):
        for i in range(response.number):
            top = response.top[i]
            right = response.right[i]
            bottom = response.bottom[i]
            left = response.left[i]
            cv2.rectangle(self.image,(left,top),(right,bottom),(255,0,0),4)
        cv2.imshow('Face Detect Result',self.image)
        cv2.waitKey(0)


def main():
    rclpy.init()
    node = FaceDetectClientNode()
    node.update_detect_model('hog')
    node.send_request()
    node.update_detect_model('cnn')
    node.send_request()
    rclpy.spin(node)
    rclpy.shutdown()