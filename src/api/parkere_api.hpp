// Singleton that exposes API methods
class ParkereAPI
{
private:
    ParkereAPI();
public:
    static ParkereAPI& instance() {
        static ParkereAPI obj;
        return obj;
    }
};