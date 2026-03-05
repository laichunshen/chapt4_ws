#include "rclcpp/rclcpp.hpp"
#include "chapt4_interfaces/srv/partol.hpp"
#include <chrono>
#include <ctime>
#include "rcl_interfaces/msg/parameter.hpp"
#include "rcl_interfaces/msg/parameter_type.hpp"
#include "rcl_interfaces/msg/parameter_value.hpp"
#include "rcl_interfaces/srv/set_parameters.hpp"

using SetP = rcl_interfaces::srv::SetParameters;
using namespace std::chrono_literals;
using Partol = chapt4_interfaces::srv::Partol;

class Partol_Control_Node :public rclcpp::Node
{
    private:
        rclcpp::TimerBase::SharedPtr timer_;
        rclcpp::Client<Partol>::SharedPtr partol_client_;

    public:
        Partol_Control_Node(const std::string& node_name):Node(node_name)
        {
            this->declare_parameter("k", 0.0);
            srand(time(NULL));
            partol_client_ = this->create_client<Partol>("partol");
            timer_ = this->create_wall_timer(10s,[&]() ->void {
                while(!this->partol_client_->wait_for_service(1s))
                {
                    if(!rclcpp::ok()){
                        RCLCPP_ERROR(this->get_logger(),"等待服务上线过程中,rclcpp挂了,我先退下了");
                        return;
                    }
                    RCLCPP_INFO(this->get_logger(),"等待服务上线过程中...");
                }

                auto request = std::make_shared<Partol::Request>();
                request->target_x = rand() % 15;
                request->target_y = rand() % 15;
                RCLCPP_INFO(this->get_logger(),"准备好目标点%f,%f",request->target_x,request->target_y);

                this->partol_client_->async_send_request(request,[&]
                    (rclcpp::Client<Partol>::SharedFuture result_future) ->void {
                        auto response = result_future.get();
                        if(response->result == Partol::Response::SUCCESS){
                            RCLCPP_INFO(this->get_logger(),"请求巡逻目标点成功");
                        }
                        if(response->result == Partol::Response::FAIL){
                            RCLCPP_INFO(this->get_logger(),"请求巡逻目标点失败");
                        }
                });
            });
        };

        SetP::Response::SharedPtr call_set_parameters(
            const rcl_interfaces::msg::Parameter &param)
        {
            //创建客户端，等待服务端上线
            auto param_client_ = this->create_client<SetP>("turtle_control/set_parameters");
            while(!param_client_->wait_for_service(1s))
            {
                if(!rclcpp::ok()){
                    RCLCPP_ERROR(this->get_logger(),"等待服务上线过程中,rclcpp挂了,我先退下了");
                    return nullptr;
                }
                RCLCPP_INFO(this->get_logger(),"等待服务上线过程中...");
            }

            auto request = std::make_shared<SetP::Request>();
            request->parameters.push_back(param);
            auto future = param_client_->async_send_request(request);
            rclcpp::spin_until_future_complete(this->get_node_base_interface(), future);
            auto response =  future.get();
            return response;
        };


        void update_server_param_k(double k)
        {
            rcl_interfaces::msg::Parameter param;
            //auto param = rcl_interfaces::msg::Parameter();
            param.name = "k";
            auto param_value = rcl_interfaces::msg::ParameterValue();
            param_value.type = rcl_interfaces::msg::ParameterType::PARAMETER_DOUBLE;
            param_value.double_value = k;
            param.value = param_value;
            auto response = this->call_set_parameters(param);
            if(response == nullptr){
                RCLCPP_ERROR(this->get_logger(),"参数更新失败");
                return;
            }
            for(auto result : response->results){
                if(result.successful){
                    RCLCPP_INFO(this->get_logger(),"参数更新成功");
                }else{
                    RCLCPP_ERROR(this->get_logger(),"参数更新失败,原因：%s",result.reason.c_str());
                }
            }
            
        };    
};

int main(int argc,char* argv[])
{
    rclcpp::init(argc,argv);
    auto node = std::make_shared<Partol_Control_Node>("partol_client");
    node->update_server_param_k(4.0);
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}